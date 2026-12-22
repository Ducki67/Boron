#include "pch.h"
#include <unordered_set>
#include "../Public/FortInventory.h"
#include "../../Erbium/Public/Configuration.h"
#include "../Public/FortKismetLibrary.h"
#include "../Public/FortPlayerControllerAthena.h"
#include "../Public/FortPlayerPawnAthena.h"
#include "../Public/FortWeapon.h"
#include "../Public/FortWeaponMods.h"
#include <ShlObj.h>
#include <DbgHelp.h>
#include <intrin.h>
#pragma comment(lib, "dbghelp.lib")

uint32_t OnItemInstanceAddedVft;
extern const char* g_GiveTag;

static void LogGiveCaller(void* Ret)
{
    static bool symInit = false;
    auto prc = GetCurrentProcess();
    if (!symInit) { symInit = true; SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_DEFERRED_LOADS); SymInitialize(prc, nullptr, TRUE); }

    char buf[sizeof(IMAGEHLP_SYMBOL64) + 512]{};
    auto sym = (IMAGEHLP_SYMBOL64*)buf;
    sym->SizeOfStruct = sizeof(IMAGEHLP_SYMBOL64);
    sym->MaxNameLength = 500;

    DWORD64 disp64 = 0;
    const char* name = SymGetSymFromAddr64(prc, (ULONG64)Ret, &disp64, sym) ? sym->Name : "?";

    IMAGEHLP_LINE64 line{};
    line.SizeOfStruct = sizeof(IMAGEHLP_LINE64);
    DWORD disp32 = 0;

    if (SymGetLineFromAddr64(prc, (ULONG64)Ret, &disp32, &line))
        BORON_LOG("[Boron][GiveTrace] caller=%s [%s:%lu]\n", name, line.FileName, line.LineNumber);
    else
        BORON_LOG("[Boron][GiveTrace] caller=%s (no line info) addr=%p\n", name, Ret);
}

static int32* CH6LoadedAmmo(FFortItemEntry* Entry)
{
    static UObject* Cache = nullptr;
    return (int32*)CH6Component(Entry, "FortItemComponentData_LoadedAmmo", &Cache);
}

template <typename T>
static void UnshareArray(TArray<T>& Array, size_t ElementSize)
{
    if (!Array.Data || Array.Num() <= 0)
    {
        Array.Data = nullptr;
        Array.NumElements = Array.MaxElements = 0;
        return;
    }
    auto NewData = FMemory::Malloc(ElementSize * Array.Num());
    memcpy(NewData, Array.Data, ElementSize * Array.Num());
    Array.Data = (T*)NewData;
    Array.MaxElements = Array.Num();
}

static std::unordered_set<const UFortItemDefinition*> CH6LinkedDefs;

static void InitAttributeSetCH6(UAbilitySystemComponent* AbilitySystemComponent, const UClass* SetClass, int32 Category, int32 SubCategory, const std::string& Package, const char* Who)
{
    static auto SpawnedAttributesOffset = AbilitySystemComponent->GetOffset("SpawnedAttributes");
    if (SpawnedAttributesOffset == (uint32)-1)
        return;

    BORON_LOG_ON("[Boron][Gadget] pre-init %s set=%s\n", Who, SetClass->Name.ToString().c_str());
    AbilitySystemComponent->K2_InitStats(SetClass, nullptr);

    UObject* AttributeSet = nullptr;
    auto& SpawnedAttributes = *(TArray<UObject*>*)(__int64(AbilitySystemComponent) + SpawnedAttributesOffset);
    for (auto& Spawned : SpawnedAttributes)
        if (Spawned && Spawned->IsA(SetClass))
            AttributeSet = Spawned;

    std::string SetName = SetClass->Name.ToString().c_str();
    FName CategoryName(Category);
    FName SubCategoryName(SubCategory);
    std::string Prefix = std::string(CategoryName.ToString().c_str()) + "." + SubCategoryName.ToString().c_str() + "." + SetName + ".";

    auto PluginEnd = Package.find('/', 1);
    auto SetBase = SetName.ends_with("AttributeSet") ? SetName.substr(0, SetName.size() - 12) : SetName;
    const UCurveTable* Table = nullptr;
    if (AttributeSet && PluginEnd != std::string::npos)
    {
        auto TablePath = Package.substr(0, PluginEnd) + "/DataTables/" + SetBase + "AttributeData." + SetBase + "AttributeData";
        Table = FindObject<UCurveTable>(std::wstring(TablePath.begin(), TablePath.end()).c_str());
    }

    int Applied = 0;
    if (Table)
        for (auto& [RowName, Curve] : Table->RowMap)
        {
            std::string Row = RowName.ToString().c_str();
            if (!Row.starts_with(Prefix))
                continue;
            auto AttributeOffset = AttributeSet->GetOffset(Row.substr(Prefix.size()).c_str());
            if (AttributeOffset == (uint32)-1)
                continue;
            float Value = 0.f;
            UDataTableFunctionLibrary::EvaluateCurveTableRow(Table, RowName, 1.f, nullptr, &Value, FString());
            *(float*)(__int64(AttributeSet) + AttributeOffset + 8) = Value;
            *(float*)(__int64(AttributeSet) + AttributeOffset + 0xC) = Value;
            Applied++;
        }

    BORON_LOG("[Boron][Gadget] %s set=%s prefix=%s attrset=%p table=%p applied=%d\n", Who, SetName.c_str(), Prefix.c_str(), AttributeSet, Table, Applied);
}

static void ApplyGadgetAttributesCH6(const UFortItemDefinition* Def, AActor* InventoryOwner)
{
    auto PlayerController = (AFortPlayerControllerAthena*)InventoryOwner;
    if (!PlayerController || !PlayerController->PlayerState || !PlayerController->PlayerState->AbilitySystemComponent)
        return;

    static auto AttributeSetOffset = Def->GetOffset("AttributeSet");
    static auto InitKeyOffset = Def->GetOffset("AttributeInitKey");
    if (AttributeSetOffset == (uint32)-1 || InitKeyOffset == (uint32)-1)
        return;

    auto SetClass = ((TSoftClassPtr<UClass>*)(__int64(Def) + AttributeSetOffset))->Get();
    if (!SetClass)
        return;

    std::string Package = Def->Outer ? Def->Outer->Name.ToString().c_str() : "";
    InitAttributeSetCH6(PlayerController->PlayerState->AbilitySystemComponent, SetClass, *(int32*)(__int64(Def) + InitKeyOffset), *(int32*)(__int64(Def) + InitKeyOffset + 4), Package, Def->Name.ToString().c_str());
}

void ApplyGFPPlayerAttributesCH6(AActor* InventoryOwner)
{
    auto PlayerController = (AFortPlayerControllerAthena*)InventoryOwner;
    if (!Offsets::IsSeason34() || !PlayerController || !PlayerController->PlayerState || !PlayerController->PlayerState->AbilitySystemComponent)
        return;

    static auto StateMachineClass = FindClass("GameFeaturePluginStateMachine");
    static auto ActionClass = FindClass("FortGameFeatureAction_AddAttributesToPlayer");
    if (!StateMachineClass || !ActionClass)
        return;

    std::vector<std::pair<const UObject*, uint8>> GFDs;
    uint8 ActiveState = 0;
    for (int i = 0; i < TUObjectArray::Num(); i++)
    {
        auto Object = TUObjectArray::GetObjectByIndex(i);
        if (!Object || !Object->Class || Object->IsDefaultObject() || !Object->IsA(StateMachineClass))
            continue;
        auto State = *(uint8*)(__int64(Object) + 0x28);
        if (auto GFD = *(const UObject**)(__int64(Object) + 0xD8))
            GFDs.push_back({ GFD, State });
        if (State > ActiveState)
            ActiveState = State;
    }

    int Sets = 0;
    for (auto& [GFD, State] : GFDs)
    {
        if (State != ActiveState)
            continue;
        auto ActionsOffset = GFD->GetOffset("Actions");
        if (ActionsOffset == (uint32)-1)
            continue;
        auto& Actions = *(TArray<UObject*>*)(__int64(GFD) + ActionsOffset);
        for (int j = 0; j < Actions.Num(); j++)
        {
            auto Action = Actions[j];
            if (!Action || !Action->IsA(ActionClass))
                continue;
            static auto AttributesOffset = Action->GetOffset("Attributes");
            if (AttributesOffset == (uint32)-1)
                continue;
            auto& Attributes = *(TArray<uint8>*)(__int64(Action) + AttributesOffset);
            for (int k = 0; k < Attributes.Num(); k++)
            {
                auto Entry = (uint8*)Attributes.Data + k * 40;
                auto SetClass = ((TSoftClassPtr<UClass>*)Entry)->Get();
                if (!SetClass)
                    continue;
                std::string Package = GFD->Outer ? GFD->Outer->Name.ToString().c_str() : "";
                InitAttributeSetCH6(PlayerController->PlayerState->AbilitySystemComponent, SetClass, *(int32*)(Entry + 32), *(int32*)(Entry + 36), Package, GFD->Name.ToString().c_str());
                Sets++;
            }
        }
    }
    BORON_LOG("[Boron][GFPAttr] activeState=%d gfds=%zu sets=%d\n", (int)ActiveState, GFDs.size(), Sets);
}

UFortWorldItem* AFortInventory::GiveItem(const UFortItemDefinition* Def, int Count, int LoadedAmmo, int Level, bool ShowPickupNoti, bool updateInventory, int PhantomReserveAmmo,
                                         TArray<FFortItemEntryStateValue> StateValues)
{
#if 0
    static int gtn = 0;
    if (gtn++ < 8)
        LogGiveCaller(_ReturnAddress());
#endif

    if (!this || !Def || !Count)
        return nullptr;
    if (!FFortItemEntry::HasCount())
    {
        auto CH6Item = (UFortWorldItem*)Def->CreateTemporaryItemInstanceBP(Count, Level);
        if (!CH6Item)
            return nullptr;
        CH6Item->SetOwningControllerForTemporaryItem(Owner);
        if (CH6Item->HasOwnerInventory())
            CH6Item->OwnerInventory = this;
        else if (CH6Item->HasOwnerInventoryWeak())
            CH6Item->OwnerInventoryWeak = this;

        if (FFortItemEntry::HasItemEntryID())
        {
            auto& EntryID = CH6Item->ItemEntry.ItemEntryID;
            if (EntryID.A == 0 && EntryID.B == 0 && EntryID.C == 0 && EntryID.D == 0)
                CoCreateGuid((GUID*)&EntryID);
        }

        if (Def->IsA<UFortWeaponRangedItemDefinition>() && Offsets::Is3400())
        {
            auto Stats = LoadedAmmo >= 0 ? nullptr : GetStats((UFortWeaponItemDefinition*)Def);
            CH6Item->ItemEntry.LoadedAmmo = LoadedAmmo >= 0 ? LoadedAmmo : (Stats ? Stats->ClipSize : 0);
        }
        else if (Def->IsA<UFortWeaponRangedItemDefinition>())
            CH6Item->ItemEntry.LoadedAmmo = LoadedAmmo >= 0 ? LoadedAmmo : ((int32 (*)(UFortWorldItem*))CH6Item->Vft[Offsets::IsSeason34() ? 0x7F : 0x82])(CH6Item);
        else if (Offsets::IsSeason34() && Def->IsA<UFortGadgetItemDefinition>())
            if (auto GadgetWeapon = (UFortWeaponItemDefinition*)((UFortGadgetItemDefinition*)Def)->GetWeaponItemDefinition())
                if (auto GadgetStats = GetStats(GadgetWeapon))
                    CH6Item->ItemEntry.LoadedAmmo = LoadedAmmo >= 0 ? LoadedAmmo : GadgetStats->ClipSize;
        if (Offsets::IsSeason34() && Def->IsA<UFortGadgetItemDefinition>())
            ApplyGadgetAttributesCH6(Def, Owner);

        auto& CH6Rep = this->Inventory.ReplicatedEntries.Add(CH6Item->ItemEntry, FFortItemEntry::Size());
        if (Offsets::FortniteCL == 39768313 || Offsets::IsItemShape34())
            ((FFortItemEntry * (*)(FFortItemEntry*, const FFortItemEntry*))(Memcury::PE::GetModuleBase() + (Offsets::FortniteCL == 41753727 ? 0x4371F38 : Offsets::FortniteCL == 41588354 ? 0x4A8A8BC : Offsets::FortniteCL == 40965447 ? 0x3B927BC : Offsets::FortniteCL == 40567068 ? 0x3E60A14 : Offsets::FortniteCL == 40085084 ? 0x43DA988 : 0x3B1BA38)))(&CH6Rep, &CH6Item->ItemEntry);
        this->Inventory.ItemInstances.Add(CH6Item);

        if (updateInventory)
        {
            bRequiresLocalUpdate = true;
            bRequiresSaving = true;
            HandleInventoryLocalUpdate();
            Inventory.MarkItemDirty(CH6Rep);
            ForceNetUpdate();
        }

        if (OnItemInstanceAddedVft)
            ((bool (*)(const UFortWorldItem*, const IInterface*))CH6Item->Vft[OnItemInstanceAddedVft])(CH6Item, Owner->GetInterface(IFortInventoryOwnerInterface::StaticClass()));

        if (Offsets::IsItemShape34() && Def->HasDataList())
        {
            static auto LinkStruct = (const UStruct*)FindStruct("FortItemComponentData_ItemLinking");
            for (auto& ItemData : Def->DataList)
            {
                if (!LinkStruct || ItemData.ScriptStruct != LinkStruct || !ItemData.Struct)
                    continue;
                auto LinkedDef = (const UFortItemDefinition*)((TSoftObjectPtr<UFortItemDefinition>*)ItemData.Struct)->Get();
                if (!LinkedDef || LinkedDef == Def || CH6LinkedDefs.contains(Def))
                    break;
                CH6LinkedDefs.insert(LinkedDef);
                auto Linked = GiveItem(LinkedDef, 1, -1, Level, false, updateInventory);
                if (Linked)
                {
                    static UObject* LinkCache = nullptr;
                    auto PrimaryGuid = CH6Item->ItemEntry.ItemGuid;
                    auto LinkedGuid = Linked->ItemEntry.ItemGuid;
                    auto SetLink = [&](FFortItemEntry* Entry, const FGuid& Target)
                    {
                        if (auto LinkData = (FGuid*)CH6AddComponent(Entry, "FortItemComponentData_ItemLinkingRuntime", &LinkCache, sizeof(FGuid)))
                            *LinkData = Target;
                    };
                    SetLink(&CH6Item->ItemEntry, LinkedGuid);
                    SetLink(&Linked->ItemEntry, PrimaryGuid);
                    for (int i = 0; i < Inventory.ReplicatedEntries.Num(); i++)
                    {
                        auto& RepEntry = Inventory.ReplicatedEntries.Get(i, FFortItemEntry::Size());
                        if (RepEntry.ItemGuid == PrimaryGuid || RepEntry.ItemGuid == LinkedGuid)
                        {
                            SetLink(&RepEntry, RepEntry.ItemGuid == PrimaryGuid ? LinkedGuid : PrimaryGuid);
                            Inventory.MarkItemDirty(RepEntry);
                        }
                    }
                }
                BORON_LOG("[Boron][CH6Link] %s -> %s linked=%p\n", Def->Name.ToString().c_str(), LinkedDef->Name.ToString().c_str(), (void*)Linked);
                break;
            }
        }

        static int ch6Logs = 0;
        if (ch6Logs++ < 12)
            BORON_LOG("[Boron][CH6Inv] gave %s x%d item=%p repEntries=%d instances=%d entrySize=0x%x\n", Def->Name.ToString().c_str(), Count, (void*)CH6Item, Inventory.ReplicatedEntries.Num(),
                   Inventory.ItemInstances.Num(), (int)FFortItemEntry::Size());
        return CH6Item;
    }
    UFortWorldItem* Item = (UFortWorldItem*)Def->CreateTemporaryItemInstanceBP(Count, Level);
    Item->SetOwningControllerForTemporaryItem(Owner);
    if (Item->HasOwnerInventory())
        Item->OwnerInventory = this;
    else if (Item->HasOwnerInventoryWeak())
        Item->OwnerInventoryWeak = this;
    if (FFortItemEntry::HasParentInventory())
        Item->ItemEntry.ParentInventory = this;
    Item->ItemEntry.LoadedAmmo = LoadedAmmo;
    if (Item->ItemEntry.HasPhantomReserveAmmo())
        Item->ItemEntry.PhantomReserveAmmo = PhantomReserveAmmo;
    if (auto WeaponDef = Def->Cast<UFortWeaponItemDefinition>())
    {
        if (FFortItemEntry::HasWeaponModSlots())
        {
            if (WeaponDef->GetFunction("GetWeaponModSlots"))
            {
                auto Slots = WeaponDef->GetWeaponModSlots();

                if (Slots.Num() > 0)
                {
                    Item->ItemEntry.GetWeaponModSlots() = Slots;

                    static int mn = 0;

                    if (mn++ < 40)
                        BORON_LOG("[Boron][Mods] %s spawned with %d mod slot(s) via=%s\n", Def->Name.ToString().c_str(), Slots.Num(), g_GiveTag);
                }
            }
        }
    }
    if (Item->ItemEntry.HasStateValues() && StateValues.Num() > 0)
    {
        auto NewData = FMemory::Malloc(FFortItemEntryStateValue::Size() * StateValues.Num());
        memcpy(NewData, StateValues.Data, FFortItemEntryStateValue::Size() * StateValues.Num());
        Item->ItemEntry.StateValues.NumElements = StateValues.Num();
        Item->ItemEntry.StateValues.MaxElements = StateValues.Max();
        Item->ItemEntry.StateValues.Data = (FFortItemEntryStateValue*)NewData;
    }

    if (Item->ItemEntry.ItemGuid.A == 0 && Item->ItemEntry.ItemGuid.B == 0 && Item->ItemEntry.ItemGuid.C == 0 && Item->ItemEntry.ItemGuid.D == 0)
    {
        CoCreateGuid((GUID*)&Item->ItemEntry.ItemGuid);

        if (FFortItemEntry::HasTrackerGuid() && Item->ItemEntry.TrackerGuid.A == 0 && Item->ItemEntry.TrackerGuid.B == 0 && Item->ItemEntry.TrackerGuid.C == 0 && Item->ItemEntry.TrackerGuid.D == 0)
            CoCreateGuid((GUID*)&Item->ItemEntry.TrackerGuid);
    }

    auto& repEntry = this->Inventory.ReplicatedEntries.Add(Item->ItemEntry, FFortItemEntry::Size());
    if (Offsets::FortniteCL == 38202817)
    {
        memset((void*)&repEntry, 0, FFortItemEntry::Size());
        ((FFortItemEntry * (*)(FFortItemEntry*))(Memcury::PE::GetModuleBase() + 0x1BC4DB4))(&repEntry);
        ((FFortItemEntry * (*)(FFortItemEntry*, const FFortItemEntry*))(Memcury::PE::GetModuleBase() + 0x1BC5450))(&repEntry, &Item->ItemEntry);
    }
    else if (Offsets::Is3300() && Offsets::Cl3300(0x36A56A8))
    {
        memset((void*)&repEntry, 0, FFortItemEntry::Size());
        ((FFortItemEntry * (*)(FFortItemEntry*, const FFortItemEntry*))(Memcury::PE::GetModuleBase() + Offsets::Cl3300(0x36A56A8)))(&repEntry, &Item->ItemEntry);
    }
    else if (Offsets::FortniteCL == 37770125 || Offsets::Is3310())
    {
        if (repEntry.HasStateValues())
            UnshareArray(repEntry.StateValues, FFortItemEntryStateValue::Size());
        if (FFortItemEntry::HasWeaponModSlots())
            UnshareArray(repEntry.WeaponModSlots, FFortWeaponModSlot::Size());
    }
    repEntry.bIsReplicatedCopy = true;
    this->Inventory.ItemInstances.Add(Item);

    /*if (Item->ItemEntry.ItemDefinition->bForceFocusWhenAdded)
    {
        ((AFortPlayerControllerAthena*)Owner)->ServerExecuteInventoryItem(Item->ItemEntry.ItemGuid);
        ((AFortPlayerControllerAthena*)Owner)->ClientEquipItem(Item->ItemEntry.ItemGuid, true);
    }*/

    if (VersionInfo.FortniteVersion < 3)
    {
        auto PlayerController = (AFortPlayerControllerAthena*)Owner;
        if (IsPrimaryQuickbar(Def) || Def->ItemType == EFortItemType::GetBuildingPiece() || Def->ItemType == EFortItemType::GetTrap() || Def->ItemType == EFortItemType::GetWeaponHarvest())
        {
            // auto& QuickBar = (IsPrimaryQuickbar(Def) || Def->ItemType == EFortItemType::GetWeaponHarvest()) ? PlayerController->QuickBars->PrimaryQuickBar :
            // PlayerController->QuickBars->SecondaryQuickBar;

            // auto QuickbarSlot = (FQuickBarSlot*)malloc(FQuickBarSlot::Size());
            // memset(QuickbarSlot, 0, FQuickBarSlot::Size());

            // QuickbarSlot->bEnabled = true;

            /*for (int i = 0; i < QuickBar.Slots.Num(); i++)
            {
                auto& Slot = QuickBar.Slots.Get(i, FQuickBarSlot::Size());

                if (Slot.Items.Num() > 0)
                    continue;

                Slot.Items.Add(Item->ItemEntry.ItemGuid);
                break;
            }*/
            // QuickBar.Slots.Add(*QuickbarSlot, FQuickBarSlot::Size());
            // free(QuickbarSlot);

            /*if (IsPrimaryQuickbar(Def))
                PlayerController->QuickBars->OnRep_PrimaryQuickBar();
            else
                PlayerController->QuickBars->OnRep_SecondaryQuickBar();*/
            ((AFortPlayerControllerAthena*)Owner)->QuickBars->ServerAddItemInternal(Item->ItemEntry.ItemGuid, !(IsPrimaryQuickbar(Def) || Def->ItemType == EFortItemType::GetWeaponHarvest()), -3);
        }

        if (Def->ItemType == EFortItemType::GetWeaponHarvest())
        {
            // PlayerController->ServerExecuteInventoryItem(Item->ItemEntry.ItemGuid);
            // PlayerController->QuickBars->ServerActivateSlotInternal(0, 0, 0.f, true);
        }
    }

    if (updateInventory)
    {
        // Update(&Item->ItemEntry);

        bRequiresLocalUpdate = true;
        bRequiresSaving = true;

        HandleInventoryLocalUpdate(); // calls UpdateItemInstances, the func we actually want

        repEntry.bIsDirty = false;
        Inventory.MarkItemDirty(repEntry);
        ForceNetUpdate();
        Item->ItemEntry.bIsDirty = true;
    }

    if (OnItemInstanceAddedVft)
        ((bool (*)(const UFortWorldItem*, const IInterface*))Item->Vft[OnItemInstanceAddedVft])(Item, Owner->GetInterface(IFortInventoryOwnerInterface::StaticClass()));

    return Item;
}

int64* CH6StackSize(FFortItemEntry* Entry);
UFortWorldItem* AFortInventory::GiveItem(FFortItemEntry& entry, int Count, bool ShowPickupNoti, bool updateInventory)
{
    if (!FFortItemEntry::HasCount())
    {
        if (Count == -1)
        {
            auto EntryStack = CH6StackSize(&entry);
            Count = EntryStack ? (int)*EntryStack : 1;
        }
        auto Loaded = CH6LoadedAmmo(&entry);
        return GiveItem(entry.ItemDefinition, Count, Loaded ? *Loaded : (Offsets::Is3400() && entry.LoadedAmmo > 0 ? entry.LoadedAmmo : -1), 0, ShowPickupNoti, updateInventory);
    }

    if (Count == -1)
        Count = entry.Count;

    auto Item = GiveItem(entry.ItemDefinition, Count, entry.LoadedAmmo, entry.Level, ShowPickupNoti, updateInventory, entry.HasPhantomReserveAmmo() ? entry.PhantomReserveAmmo : 0,
                         entry.HasStateValues() ? entry.StateValues : TArray<FFortItemEntryStateValue>{});

    if (Item && VersionInfo.EngineVersion >= 5.4)
    {
        WeaponMods::CarryEntryMods(&entry, &Item->ItemEntry);

        FGuid RealGuid = Item->ItemEntry.HasItemGuid() ? Item->ItemEntry.ItemGuid : FGuid();
        FFortItemEntry* RepEntry = nullptr;

        for (int i = Inventory.ReplicatedEntries.Num() - 1; i >= 0; i--)
        {
            auto& Rep = Inventory.ReplicatedEntries.Get(i, FFortItemEntry::Size());

            if (Rep.ItemDefinition == entry.ItemDefinition && Rep.HasItemGuid())
            {
                RealGuid = Rep.ItemGuid;
                RepEntry = &Rep;
                break;
            }
        }

        int Stored = WeaponMods::StoreFromEntry(&entry, RealGuid);
        int Shown = Stored > 0 && RepEntry ? WeaponMods::ShowOnEntry(RepEntry, RealGuid) : 0;

        if (Shown > 0)
            SetRequiresUpdate();

        static int gn = 0;

        if (Stored > 0 && Utils::LogBudget(gn, 20, "[Mods] keep on pickup"))
            BORON_LOG("[Boron][Mods] %s stored %d mod(s), %d shown on entry (rep=%p)\n", entry.ItemDefinition ? entry.ItemDefinition->Name.ToString().c_str() : "?", Stored, Shown, (void*)RepEntry);
    }

    return Item;
}

void AFortInventory::SetRequiresUpdate()
{
    Inventory.MarkArrayDirty();
    bRequiresLocalUpdate = true;
    bRequiresSaving = true;
    HandleInventoryLocalUpdate();

    ForceNetUpdate();
}

void AFortInventory::Update(FFortItemEntry* Entry)
{
    if (!Entry)
        return SetRequiresUpdate();

    if (Entry->bIsReplicatedCopy)
    {
        Entry->bIsDirty = false;
        Inventory.MarkItemDirty(*Entry);
        SetRequiresUpdate();
        goto _out;
    }

    if (Entry->ItemGuid.A == 0 && Entry->ItemGuid.B == 0 && Entry->ItemGuid.C == 0 && Entry->ItemGuid.D == 0)
        goto _out;

    for (int i = 0; i < Inventory.ReplicatedEntries.Num(); i++)
    {
        auto& repEntry = Inventory.ReplicatedEntries.Get(i, FFortItemEntry::Size());

        if (repEntry.ItemGuid == Entry->ItemGuid)
        {
            if (FFortItemEntry::HasCount())
                repEntry = *Entry;
            else if (&repEntry != Entry)
            {
                repEntry.Count = Entry->Count;
                repEntry.LoadedAmmo = Entry->LoadedAmmo;
                repEntry.PhantomReserveAmmo = Entry->PhantomReserveAmmo;
                repEntry.Durability = Entry->Durability;
            }
            repEntry.bIsDirty = false;
            Inventory.MarkItemDirty(repEntry);
            SetRequiresUpdate();
            break;
        }
    }
_out:
    return;
    /*bRequiresLocalUpdate = true;
    HandleInventoryLocalUpdate();

    return Entry ? Inventory.MarkItemDirty(*Entry) : Inventory.MarkArrayDirty();*/
}

uint64_t ClearAbility_;
void AFortInventory::RemoveWeaponAbilities(AActor* Weapon__Uncasted)
{
    auto Weapon = (AFortWeapon*)Weapon__Uncasted;
    auto ClearAbility = [](UAbilitySystemComponent* Asc, FGameplayAbilitySpecHandle& Handle)
    {
        if (!Asc)
            return;
        if (ClearAbility_)
            return ((void (*)(UAbilitySystemComponent*, FGameplayAbilitySpecHandle&))ClearAbility_)(Asc, Handle);
        static UFunction* ClearAbilityFn = nullptr;
        if (!ClearAbilityFn)
            ClearAbilityFn = Asc->GetFunction("ClearAbility");
        if (ClearAbilityFn)
            Asc->ProcessEvent(ClearAbilityFn, &Handle);
    };
    auto PlayerController = (AFortPlayerControllerAthena*)((AFortPlayerPawnAthena*)Weapon->Instigator)->Controller;
    if (!PlayerController)
        return;
    auto AbilitySystemComponent = PlayerController->PlayerState->AbilitySystemComponent;

    if (Weapon->PrimaryAbilitySpecHandle.Handle != -1)
    {
        ClearAbility(AbilitySystemComponent, Weapon->PrimaryAbilitySpecHandle);
        Weapon->PrimaryAbilitySpecHandle.Handle = -1;
    }
    if (Weapon->SecondaryAbilitySpecHandle.Handle != -1)
    {
        ClearAbility(AbilitySystemComponent, Weapon->SecondaryAbilitySpecHandle);
        Weapon->SecondaryAbilitySpecHandle.Handle = -1;
    }
    if (Weapon->ReloadAbilitySpecHandle.Handle != -1)
    {
        ClearAbility(AbilitySystemComponent, Weapon->ReloadAbilitySpecHandle);
        Weapon->ReloadAbilitySpecHandle.Handle = -1;
    }
    if (Weapon->ImpactAbilitySpecHandle.Handle != -1)
    {
        ClearAbility(AbilitySystemComponent, Weapon->ImpactAbilitySpecHandle);
        Weapon->ImpactAbilitySpecHandle.Handle = -1;
    }
    if (Weapon->EquippedAbilityHandles.Num())
    {
        for (int i = 0; i < Weapon->EquippedAbilityHandles.Num(); i++)
        {
            auto& Handle = Weapon->EquippedAbilityHandles.Get(i, FGameplayAbilitySpecHandle::Size());

            if (IsBadReadPtr(&Handle)) // what
                continue;

            if (Handle.Handle != -1)
            {
                ClearAbility(AbilitySystemComponent, Handle);
            }
        }
        Weapon->EquippedAbilityHandles.ResetNum();
    }

    /*if (Weapon->WeaponData->EquippedAbilitySet)
    {
        bool bRemoved = false;
        for (auto& [Key, Value] : *(TMap<FGuid, FFortAbilitySetHandle>*)& PlayerController->AppliedInGameModifierAbilitySetHandles)
            if (Key == Weapon->ItemEntryGuid)
            {
                UFortKismetLibrary::UnequipFortAbilitySet(Value);
                bRemoved = true;
                break;
            }

        if (bRemoved)
            PlayerController->ClientRemoveItemAbilitySet(Weapon->WeaponData->EquippedAbilitySet, Weapon->ItemEntryGuid);
    }*/
    if (Weapon->EquippedAbilitySetHandles.Num())
    {
        for (int i = 0; i < Weapon->EquippedAbilitySetHandles.Num(); i++)
        {
            auto& Handle = Weapon->EquippedAbilitySetHandles.Get(i, FFortAbilitySetHandle::Size());

            UFortKismetLibrary::UnequipFortAbilitySet(Handle);
        }

        PlayerController->AppliedInGameModifierAbilitySetHandles.Reset();
        Weapon->EquippedAbilitySetHandles.ResetNum();
    }
}

void AFortInventory::Remove(FGuid Guid)
{
    auto ItemEntryIdx = Inventory.ReplicatedEntries.SearchIndex([&](FFortItemEntry& entry) { return entry.ItemGuid == Guid; }, FFortItemEntry::Size());
    const UFortItemDefinition* EntryDef = nullptr;

    if (ItemEntryIdx != -1)
        EntryDef = Inventory.ReplicatedEntries.Get(ItemEntryIdx, FFortItemEntry::Size()).ItemDefinition;

    auto ItemInstanceIdx = Inventory.ItemInstances.SearchIndex([&](UFortWorldItem* entry) { return entry->ItemEntry.ItemGuid == Guid; });
    auto ItemInstance = Inventory.ItemInstances.Search([&](UFortWorldItem* entry) { return entry->ItemEntry.ItemGuid == Guid; });
    auto Instance = ItemInstance ? *ItemInstance : nullptr;

    if (ItemEntryIdx == -1 || ItemInstanceIdx == -1)
    {
        static int dsn = 0;

        if (Utils::LogBudget(dsn, 20, "[Inv] Remove desync"))
            BORON_LOG("[Boron][Inv] Remove DESYNC entryIdx=%d instanceIdx=%d entries=%d instances=%d def=%s\n",
                   ItemEntryIdx, ItemInstanceIdx, Inventory.ReplicatedEntries.Num(), Inventory.ItemInstances.Num(),
                   EntryDef ? EntryDef->Name.ToString().c_str() : "<entry missing>");
    }

    FGuid LinkedGuid{};
    bool bRemoveLinked = false;
    if (Offsets::IsItemShape34() && Instance && EntryDef && !CH6LinkedDefs.contains(EntryDef))
    {
        static UObject* LinkCache = nullptr;
        if (auto LinkData = (FGuid*)CH6Component(&Instance->ItemEntry, "FortItemComponentData_ItemLinkingRuntime", &LinkCache))
        {
            LinkedGuid = *LinkData;
            bRemoveLinked = !(LinkedGuid == Guid);
        }
    }

    if (ItemEntryIdx != -1)
        Inventory.ReplicatedEntries.Remove(ItemEntryIdx, FFortItemEntry::Size());
    if (ItemInstanceIdx != -1)
        Inventory.ItemInstances.Remove(ItemInstanceIdx);

    if (bRemoveLinked && Inventory.ItemInstances.Search([&](UFortWorldItem* entry) { return entry->ItemEntry.ItemGuid == LinkedGuid; }))
    {
        BORON_LOG("[Boron][CH6Link] removing linked item with %s\n", EntryDef->Name.ToString().c_str());
        Remove(LinkedGuid);
    }

    auto PlayerController = (AFortPlayerControllerAthena*)Owner;
    if (VersionInfo.FortniteVersion < 3 && ItemEntryIdx != -1)
    {
        auto& QuickBar = IsPrimaryQuickbar(EntryDef) ? PlayerController->QuickBars->PrimaryQuickBar : PlayerController->QuickBars->SecondaryQuickBar;
        int i = 0;
        for (i = 0; i < QuickBar.Slots.Num(); i++)
        {
            auto& Slot = QuickBar.Slots.Get(i, FQuickBarSlot::Size());

            for (auto& Item : Slot.Items)
                if (Item == Guid)
                    goto _Out;
        }
        goto _Skip;
    _Out:
        PlayerController->QuickBars->EmptySlot(!IsPrimaryQuickbar(EntryDef), i);
        PlayerController->QuickBars->ServerRemoveItemInternal(Guid, false, true);
        for (int i = 0; i < PlayerController->WorldInventory->Inventory.ReplicatedEntries.Num(); i++)
        {
            auto& Entry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Get(i, FFortItemEntry::Size());

            if (Entry.ItemDefinition->ItemType == EFortItemType::GetWeaponHarvest())
            {
                PlayerController->ServerExecuteInventoryItem(Entry.ItemGuid);
                PlayerController->QuickBars->ServerActivateSlotInternal(0, 0, 0.f, true);
            }
        }
    }

_Skip:

    bRequiresLocalUpdate = true;
    bRequiresSaving = true;

    HandleInventoryLocalUpdate(); // calls UpdateItemInstances, the func we actually want

    Inventory.MarkArrayDirty();
    ForceNetUpdate();

    if (OnItemInstanceAddedVft && Instance && Instance->ItemEntry.ItemDefinition)
    {
        ((bool (*)(const UFortWorldItem*, const IInterface*, uint32_t))Instance->Vft[OnItemInstanceAddedVft + 1])(Instance, Owner->GetInterface(IFortInventoryOwnerInterface::StaticClass()),
                                                                                                                  Instance->ItemEntry.Count);
        //((bool(*)(const UFortItemDefinition*, const IInterface*, UFortWorldItem*)) Instance->ItemEntry.ItemDefinition->Vft[OnItemInstanceAddedVft +
        // 1])(Instance->ItemEntry.ItemDefinition, Owner->GetInterface(IFortInventoryOwnerInterface::StaticClass()), Instance);
    }
    // HandleInventoryLocalUpdate();
    // Update(nullptr);
}

FFortRangedWeaponStats* AFortInventory::GetStats(const UFortWeaponItemDefinition* Def)
{
    if (!Def || !Def->WeaponStatHandle.DataTable)
        return nullptr;

    auto Val = Def->WeaponStatHandle.DataTable->RowMap.Search([Def](FName& Key, uint8_t* Value) { return Def->WeaponStatHandle.RowName == Key && Value; });

    return Val ? *(FFortRangedWeaponStats**)Val : nullptr;
}

FFortItemEntry* AFortInventory::MakeItemEntry(const UFortItemDefinition* ItemDefinition, int32 Count, int32 Level)
{
    auto ItemEntry = (FFortItemEntry*)malloc(FFortItemEntry::Size());
    memset((PBYTE)ItemEntry, 0, FFortItemEntry::Size());

    ItemEntry->MostRecentArrayReplicationKey = -1;
    ItemEntry->ReplicationID = -1;
    ItemEntry->ReplicationKey = -1;

    auto ItemDef = ItemDefinition;
    if (auto MultiWorldItemDef = ItemDef->Cast<UFortWorldMultiItemDefinition>())
    {
        ItemDef = MultiWorldItemDef->ItemInfos.Get(rand() % MultiWorldItemDef->ItemInfos.Num(), FFortWorldMultiItemInfo::Size()).ItemDefinition;
    }
    if (!FFortItemEntry::HasCount())
    {
        static auto CreateFn = UFortKismetLibrary::GetDefaultObj()->GetFunction("CreateItemEntry");
        if (!CreateFn)
        {
            ItemEntry->ItemDefinition = ItemDef;
            return ItemEntry;
        }

        auto Params = CreateFn->GetParamsNamed();
        auto Mem = (PBYTE)FMemory::Malloc(Params.Size);
        memset(Mem, 0, Params.Size);
        int32 RetOffset = -1;

        for (auto& Param : Params.NameOffsetMap)
        {
            auto P = Mem + Param.Offset;
            if (Param.Name == "InItemDefinition")
                *(const UFortItemDefinition**)P = ItemDef;
            else if (Param.Name == "InCount")
                *(int32*)P = Count;
            else if (Param.Name == "InLevel")
                *(int32*)P = Level;
            else if (Param.Name == "ReturnValue")
                RetOffset = Param.Offset;
        }

        UFortKismetLibrary::GetDefaultObj()->ProcessEvent(CreateFn, Mem);
        if (RetOffset >= 0)
            memcpy((PBYTE)ItemEntry, Mem + RetOffset, FFortItemEntry::Size());
        else
            ItemEntry->ItemDefinition = ItemDef;

        FMemory::Free(Mem);
        return ItemEntry;
    }
    ItemEntry->ItemDefinition = ItemDef;
    ItemEntry->Count = Count;
    ItemEntry->Durability = 1.f;
    ItemEntry->GameplayAbilitySpecHandle = FGameplayAbilitySpecHandle(-1);
    if (FFortItemEntry::HasParentInventory())
        ItemEntry->ParentInventory.ObjectIndex = -1;
    ItemEntry->Level = Level;
    if (auto Weapon = ItemDef->IsA<UFortGadgetItemDefinition>() ? (UFortWeaponItemDefinition*)((UFortGadgetItemDefinition*)ItemDef)->GetWeaponItemDefinition() : ItemDef->Cast<UFortWeaponItemDefinition>())
    {
        auto Stats = GetStats(Weapon);
        if (Stats)
        {
            ItemEntry->LoadedAmmo = Stats->ClipSize;

            if (Weapon->HasbUsesPhantomReserveAmmo() && Weapon->bUsesPhantomReserveAmmo)
                ItemEntry->PhantomReserveAmmo = (Stats->InitialClips - 1) * Stats->ClipSize;
        }
    }
    if (auto WeaponDef = ItemDef->Cast<UFortWeaponItemDefinition>())
        if (FFortItemEntry::HasWeaponModSlots() && WeaponDef->GetFunction("GetWeaponModSlots"))
        {
            auto Slots = WeaponDef->GetWeaponModSlots();

            if (Slots.Num() > 0)
                ItemEntry->GetWeaponModSlots() = Slots;
        }
    if (ItemEntry->HasPickupVariantIndex())
        ItemEntry->PickupVariantIndex = -1;
    if (ItemEntry->HasItemVariantDataMappingIndex())
        ItemEntry->ItemVariantDataMappingIndex = -1;
    if (ItemEntry->HasOrderIndex())
        ItemEntry->OrderIndex = -1;

    return ItemEntry;
}

uint64_t SetPickupItems;
struct FRawInstancedStruct
{
    UObject* ScriptStruct;
    uint8* Memory;
};

void* CH6Component(FFortItemEntry* Entry, const char* StructName, UObject** Cache)
{
    if (!Entry || (Offsets::FortniteCL != 39768313 && !Offsets::IsItemShape34()))
        return nullptr;
    if (!*Cache)
        *Cache = (UObject*)FindStruct(StructName);
    if (!*Cache)
        return nullptr;
    auto& List = *(TArray<FRawInstancedStruct>*)((uint8*)Entry + (Offsets::IsItemShape34() ? 0x28 : 0x30));
    for (int i = 0; i < List.Num(); i++)
    {
        auto& Data = List[i];
        if (Data.ScriptStruct == *Cache && Data.Memory)
            return Data.Memory;
    }
    return nullptr;
}

void* CH6AddComponent(FFortItemEntry* Entry, const char* StructName, UObject** Cache, int32 Size)
{
    if (auto Existing = CH6Component(Entry, StructName, Cache))
        return Existing;
    if (!Entry || !*Cache || (Offsets::FortniteCL != 39768313 && !Offsets::IsItemShape34()))
        return nullptr;
    auto Memory = FMemory::Malloc<uint8>(Size, 8);
    memset(Memory, 0, Size);
    auto& List = *(TArray<FRawInstancedStruct>*)((uint8*)Entry + (Offsets::IsItemShape34() ? 0x28 : 0x30));
    List.Add(FRawInstancedStruct{ *Cache, Memory });
    static int Logged = 0;
    if (Logged++ < 10)
        BORON_LOG("[Boron][CH6Inv] added %s to entry %p (components=%d)\n", StructName, (void*)Entry, List.Num());
    return Memory;
}

int64* CH6StackSize(FFortItemEntry* Entry)
{
    static UObject* Cache = nullptr;
    return (int64*)CH6Component(Entry, "ItemComponentData_StackSize", &Cache);
}

static AFortPickupAthena* SpawnPickupCH6(FVector Loc, const UFortItemDefinition* ItemDefinition, int Count, long long SourceTypeFlag, long long SpawnSource, AFortPlayerPawnAthena* Pawn, bool Toss, FFortItemEntry* SourceEntry = nullptr)
{
    static auto SpawnFn = UFortKismetLibrary::GetDefaultObj()->GetFunction("K2_SpawnPickupInWorld");
    if (!SpawnFn || !ItemDefinition || Count <= 0)
        return nullptr;
    auto Params = SpawnFn->GetParamsNamed();
    auto Mem = (PBYTE)FMemory::Malloc(Params.Size);
    memset(Mem, 0, Params.Size);
    int32 RetOffset = -1;
    for (auto& Param : Params.NameOffsetMap)
    {
        auto P = Mem + Param.Offset;
        if (Param.Name == "WorldContextObject")
            *(UObject**)P = UWorld::GetWorld();
        else if (Param.Name == "ItemDefinition")
            *(const UFortItemDefinition**)P = ItemDefinition;
        else if (Param.Name == "NumberToSpawn")
            *(int32*)P = Count;
        else if (Param.Name == "Position")
            *(FVector*)P = Loc;
        else if (Param.Name == "Direction")
            *(FVector*)P = Pawn ? Pawn->GetActorForwardVector() : FVector{ 1, 0, 0 };
        else if (Param.Name == "OverrideMaxStackCount")
            *(int32*)P = -1;
        else if (Param.Name == "bToss")
            *(uint8*)P = Toss;
        else if (Param.Name == "bRandomRotation")
            *(uint8*)P = 1;
        else if (Param.Name == "PickupInstigatorHandle")
            *(int32*)P = -1;
        else if (Param.Name == "SourceType")
            *(uint8*)P = (uint8)SourceTypeFlag;
        else if (Param.Name == "Source")
            *(uint8*)P = SpawnSource == -1 ? 0 : (uint8)SpawnSource;
        else if (Param.Name == "ReturnValue")
            RetOffset = Param.Offset;
    }
    UFortKismetLibrary::GetDefaultObj()->ProcessEvent(SpawnFn, Mem);
    auto Ret = RetOffset >= 0 ? *(AFortPickupAthena**)(Mem + RetOffset) : nullptr;
    FMemory::Free(Mem);
    bool bManual = false;
    if (!Ret && SetPickupItems)
    {
        auto Temp = SourceEntry ? nullptr : (UFortWorldItem*)ItemDefinition->CreateTemporaryItemInstanceBP(Count, -1);
        auto CopyFrom = SourceEntry ? SourceEntry : Temp ? &Temp->ItemEntry : nullptr;
        auto NewPickup = CopyFrom ? UWorld::SpawnActor<AFortPickupAthena>(AFortPickupAthena::StaticClass(), Pawn ? Pawn->K2_GetActorLocation() + FVector(0, 0, 50) : Loc, {}) : nullptr;
        if (NewPickup)
        {
            auto Src = SpawnSource == -1 ? 0 : (uint8_t)SpawnSource;
            TArray<FFortItemEntry> a{};
            ((void (*)(AFortPickupAthena*, FFortItemEntry*, TArray<FFortItemEntry>*, uint8_t, bool, uint8_t))SetPickupItems)(NewPickup, CopyFrom, &a, (uint8_t)SourceTypeFlag, false, Src);
            if (auto PickupStack = CH6StackSize(&NewPickup->PrimaryPickupItemEntry))
                *PickupStack = Count;
            NewPickup->TossPickup(Loc, Pawn, -1, Toss, true, (uint8)SourceTypeFlag, Src);
            Ret = NewPickup;
            bManual = true;
        }
    }
    if (auto SourceLoaded = Ret && SourceEntry ? CH6LoadedAmmo(SourceEntry) : nullptr)
        Ret->PrimaryPickupItemEntry.LoadedAmmo = *SourceLoaded;
    else if (Ret && !SourceEntry && Offsets::IsItemShape34() && ItemDefinition->IsA<UFortWeaponRangedItemDefinition>())
        if (auto Stats = AFortInventory::GetStats((UFortWeaponItemDefinition*)ItemDefinition))
            Ret->PrimaryPickupItemEntry.LoadedAmmo = Stats->ClipSize;
    if (Ret && Pawn && SourceTypeFlag == EFortPickupSourceTypeFlag::GetPlayer())
        Ret->PawnWhoDroppedPickup = Pawn;
    static int ch6Pickups = 0;
    if (ch6Pickups++ < 20)
        BORON_LOG("[Boron][CH6Pickup] %s x%d -> %p manual=%d stack=%lld\n", ItemDefinition->Name.ToString().c_str(), Count, (void*)Ret, bManual, Ret && CH6StackSize(&Ret->PrimaryPickupItemEntry) ? (long long)*CH6StackSize(&Ret->PrimaryPickupItemEntry) : -1ll);
    return Ret;
}

AFortPickupAthena* AFortInventory::SpawnPickup(FVector Loc, FFortItemEntry& Entry, long long SourceTypeFlag, long long SpawnSource, AFortPlayerPawnAthena* Pawn, int OverrideCount, bool Toss, bool RandomRotation,
                                               bool bCombine, const UClass* OverrideClass, FVector FinalLoc)
{
    if (!&Entry)
        return nullptr;
    if (!FFortItemEntry::HasCount())
    {
        auto Stack = CH6StackSize(&Entry);
        return SpawnPickupCH6(FinalLoc.X || FinalLoc.Y || FinalLoc.Z ? FinalLoc : Loc, Entry.ItemDefinition, OverrideCount != -1 ? OverrideCount : (Stack ? (int)*Stack : 1), SourceTypeFlag, SpawnSource, Pawn, Toss, &Entry);
    }
    AFortPickupAthena* NewPickup = UWorld::SpawnActor<AFortPickupAthena>(OverrideClass ? OverrideClass : AFortPickupAthena::StaticClass(), Loc, {});
    if (!NewPickup)
        return nullptr;

    if (NewPickup->HasbRandomRotation())
        NewPickup->bRandomRotation = RandomRotation;
    if (Entry.Level != -1)
        NewPickup->PrimaryPickupItemEntry.Level = Entry.Level;
    NewPickup->PrimaryPickupItemEntry.ItemDefinition = Entry.ItemDefinition;
    NewPickup->PrimaryPickupItemEntry.LoadedAmmo = Entry.LoadedAmmo;
    NewPickup->PrimaryPickupItemEntry.Count = OverrideCount != -1 ? OverrideCount : Entry.Count;
    static auto HasPhantomReserveAmmo = Entry.HasPhantomReserveAmmo();
    if (HasPhantomReserveAmmo)
        NewPickup->PrimaryPickupItemEntry.PhantomReserveAmmo = Entry.PhantomReserveAmmo;

    if (SetPickupItems)
    {
        TArray<FFortItemEntry> a{};
        if (VersionInfo.FortniteVersion >= 16)
            ((void (*)(AFortPickupAthena*, FFortItemEntry*, TArray<FFortItemEntry>*, uint8_t, bool, uint8_t))SetPickupItems)(
                NewPickup, &NewPickup->PrimaryPickupItemEntry, &a, (uint8_t)EFortPickupSourceTypeFlag::GetContainer(), false, (uint8_t)EFortPickupSpawnSource::GetChest());
        else
            ((void (*)(AFortPickupAthena*, FFortItemEntry*, TArray<FFortItemEntry>*, bool))SetPickupItems)(NewPickup, &NewPickup->PrimaryPickupItemEntry, &a, false);
    }
    else
        NewPickup->OnRep_PrimaryPickupItemEntry();
    NewPickup->PawnWhoDroppedPickup = Pawn;

    WeaponMods::ApplyToSpawnedPickup(NewPickup, &Entry);

    auto FinalLocation = Loc;

    if (FinalLoc.X || FinalLoc.Y || FinalLoc.Z)
        FinalLocation = FinalLoc;
    NewPickup->TossPickup(FinalLocation, Pawn, -1, Toss, true, (uint8)SourceTypeFlag, (uint8)SpawnSource);

    if (SpawnSource != -1)
        NewPickup->bTossedFromContainer = SpawnSource == EFortPickupSpawnSource::GetChest() || SpawnSource == EFortPickupSpawnSource::GetAmmoBox();
    if (NewPickup->bTossedFromContainer)
        NewPickup->OnRep_TossedFromContainer();

    return NewPickup;
}

AFortPickupAthena* AFortInventory::SpawnPickup(FVector Loc, const UFortItemDefinition* ItemDefinition, int Count, int LoadedAmmo, long long SourceTypeFlag, long long SpawnSource, AFortPlayerPawnAthena* Pawn,
                                               bool Toss, bool bRandomRotation, const UClass* OverrideClass)
{
    if (!FFortItemEntry::HasCount())
        return SpawnPickupCH6(Loc, ItemDefinition, Count, SourceTypeFlag, SpawnSource, Pawn, Toss);

    auto ItemEntry = MakeItemEntry(ItemDefinition, Count, -1);
    ItemEntry->LoadedAmmo = LoadedAmmo;

    auto Pickup = SpawnPickup(Loc, *ItemEntry, SourceTypeFlag, SpawnSource, Pawn, -1, Toss, true, bRandomRotation, OverrideClass);
    free(ItemEntry);
    return Pickup;
}

AFortPickupAthena* AFortInventory::SpawnPickup(ABuildingContainer* Container, FFortItemEntry& Entry, AFortPlayerPawnAthena* Pawn, int OverrideCount)
{
    if (!&Entry)
        return nullptr;

    auto ContainerLoc = Container->K2_GetActorLocation();
    auto SpawnLocation = Container->HasLootSpawnLocation_Athena() ? Container->LootSpawnLocation_Athena : Container->LootSpawnLocation;
    if (VersionInfo.FortniteVersion >= 24)
    {
        auto& ProperSpawnLoc = *(FVector3f*)(__int64(Container) + Container->LootSpawnLocation_Athena__Offset);

        SpawnLocation.X = ProperSpawnLoc.X;
        SpawnLocation.Y = ProperSpawnLoc.Y;
        SpawnLocation.Z = ProperSpawnLoc.Z;
    }
    auto Loc = ContainerLoc + (Container->GetActorForwardVector() * SpawnLocation.X) + (Container->GetActorRightVector() * SpawnLocation.Y) + (Container->GetActorUpVector() * SpawnLocation.Z);
    if (!FFortItemEntry::HasCount())
    {
        auto Stack = CH6StackSize(&Entry);
        return SpawnPickupCH6(Loc, Entry.ItemDefinition, OverrideCount != -1 ? OverrideCount : (Stack ? (int)*Stack : 1), EFortPickupSourceTypeFlag::GetContainer(), EFortPickupSpawnSource::GetChest(), Pawn, true);
    }
    AFortPickupAthena* NewPickup = UWorld::SpawnActor<AFortPickupAthena>(Loc, {});

    if (!NewPickup)
        return nullptr;

    if (NewPickup->HasbRandomRotation())
        NewPickup->bRandomRotation = true;
    NewPickup->PrimaryPickupItemEntry.Level = Entry.Level;
    NewPickup->PrimaryPickupItemEntry.ItemDefinition = Entry.ItemDefinition;
    NewPickup->PrimaryPickupItemEntry.LoadedAmmo = Entry.LoadedAmmo;
    NewPickup->PrimaryPickupItemEntry.Count = OverrideCount != -1 ? OverrideCount : Entry.Count;
    static auto HasPhantomReserveAmmo = Entry.HasPhantomReserveAmmo();
    if (HasPhantomReserveAmmo)
        NewPickup->PrimaryPickupItemEntry.PhantomReserveAmmo = Entry.PhantomReserveAmmo;

    if (SetPickupItems)
    {
        TArray<FFortItemEntry> a{};
        if (VersionInfo.FortniteVersion >= 16)
            ((void (*)(AFortPickupAthena*, FFortItemEntry*, TArray<FFortItemEntry>*, uint8_t, bool, uint8_t))SetPickupItems)(
                NewPickup, &NewPickup->PrimaryPickupItemEntry, &a, (uint8_t)EFortPickupSourceTypeFlag::GetContainer(), false, (uint8_t)EFortPickupSpawnSource::GetChest());
        else
            ((void (*)(AFortPickupAthena*, FFortItemEntry*, TArray<FFortItemEntry>*, bool))SetPickupItems)(NewPickup, &NewPickup->PrimaryPickupItemEntry, &a, false);
    }
    else
        NewPickup->OnRep_PrimaryPickupItemEntry();

    NewPickup->PawnWhoDroppedPickup = Pawn;

    WeaponMods::ApplyToSpawnedPickup(NewPickup, &Entry);

    // auto bFloorLoot = Container->IsA<ATiered_Athena_FloorLoot_01_C>() || Container->IsA<ATiered_Athena_FloorLoot_Warmup_C>();
    // UFortKismetLibrary::TossPickupFromContainer(UWorld::GetWorld(), Container, NewPickup, 1, 0, Container->LootTossConeHalfAngle_Athena, Container->LootTossDirection_Athena,
    // Container->LootTossSpeed_Athena, false);
    static auto tpfcPtr = UFortKismetLibrary::GetDefaultObj()->GetFunction("TossPickupFromContainer");
    if (tpfcPtr)
    {
        if (!UFortKismetLibrary::TossPickupFromContainer__Ptr)
            UFortKismetLibrary::TossPickupFromContainer__Ptr = tpfcPtr;

        UFortKismetLibrary::TossPickupFromContainer(UWorld::GetWorld(), Container, NewPickup, 10, (int32)std::clamp((float)rand() * 0.0003357036f, 0.f, 10.f), Container->LootTossConeHalfAngle_Athena,
                                                    Container->LootTossDirection_Athena, Container->LootTossSpeed_Athena, Container->bForceHidePickupMinimapIndicator);
    }
    else
    {
        auto FinalLoc = Loc + (Container->GetActorForwardVector() * Container->LootFinalLocation.X) + (Container->GetActorRightVector() * Container->LootFinalLocation.Y) +
                        (Container->GetActorUpVector() * Container->LootFinalLocation.Z);

        NewPickup->TossPickup(Loc, Pawn, -1, true, true, EFortPickupSourceTypeFlag::GetContainer(), EFortPickupSpawnSource::GetChest());
    }

    NewPickup->bTossedFromContainer = true;
    NewPickup->OnRep_TossedFromContainer();

    return NewPickup;
}

bool AFortInventory::IsPrimaryQuickbar(const UFortItemDefinition* ItemDefinition)
{
    static auto AugmentClass = VersionInfo.FortniteVersion >= 28 ? FindClass("FortPlayerAugmentItemDefinition") : nullptr;
    if (CH6LinkedDefs.contains(ItemDefinition))
        return false;
    if (AugmentClass && ItemDefinition->IsA(AugmentClass))
        return false;

    return ItemDefinition->ItemType == EFortItemType::GetWeaponHarvest() || ItemDefinition->ItemType == EFortItemType::GetWorldResource() || ItemDefinition->ItemType == EFortItemType::GetAmmo() ||
                   ItemDefinition->ItemType == EFortItemType::GetTrap() || ItemDefinition->ItemType == EFortItemType::GetBuildingPiece() || ItemDefinition->ItemType == EFortItemType::GetEditTool() ||
                   ItemDefinition->ItemType == EFortItemType::GetIngredient() || (ItemDefinition->HasbForceIntoOverflow() && ItemDefinition->bForceIntoOverflow)
               ? false
               : true;
}

void AFortInventory::UpdateEntry(FFortItemEntry& Entry)
{
    if (!this)
        return; // wtf 3.5

    /*auto ent = Inventory.ReplicatedEntries.Search([&](FFortItemEntry& item)
        { return item.ItemGuid == Entry.ItemGuid; }, FFortItemEntry::Size());
    if (ent)
        *ent = Entry;*/

    /*auto ent2 = Inventory.ItemInstances.Search([&](UFortWorldItem* item)
        { return item->ItemEntry.ItemGuid == Entry.ItemGuid; });
    if (ent2)
        (*ent2)->ItemEntry = Entry;*/
    // memcpy((PBYTE)&(*ent)->ItemEntry, (const PBYTE)&Entry, FFortItemEntry::Size());

    Update(&Entry);
}

bool RemoveInventoryItem(IInterface* Interface, FGuid& ItemGuid, int Count, bool bForceRemoval)
{
    if (GameRuleConfig::bInfiniteAmmo)
        return true;

    static auto InterfaceOffset = []() -> __int64
    {
        if (Offsets::Is3400())
        {
            auto DefaultPC = AFortPlayerControllerAthena::GetDefaultObj();
            if (auto DefaultInterface = DefaultPC ? DefaultPC->GetInterface(IFortInventoryOwnerInterface::StaticClass()) : nullptr)
                return __int64(DefaultInterface) - __int64(DefaultPC);
        }
        return FindClass("FortPlayerController")->GetSuper()->GetPropertiesSize() + (VersionInfo.EngineVersion >= 4.27 ? 16 : 8);
    }();
    auto PlayerController = (AFortPlayerControllerAthena*)(__int64(Interface) - InterfaceOffset);

    static int RemoveLogs = 0;
    if (RemoveLogs++ < 25)
        BORON_LOG("[Boron][RemoveItem] offset=0x%llX pc=%p count=%d force=%d infinite=%d\n", (unsigned long long)InterfaceOffset, (void*)PlayerController, Count, (int)bForceRemoval, (int)GameRuleConfig::bInfiniteAmmo);

    if (PlayerController->bInfiniteAmmo)
        return true;

    auto ItemP = PlayerController->WorldInventory->Inventory.ItemInstances.Search([&](UFortWorldItem* entry) { return entry->ItemEntry.ItemGuid == ItemGuid; });
    auto itemEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry) { return entry.ItemGuid == ItemGuid; }, FFortItemEntry::Size());

    if (ItemP)
    {

        auto Item = *ItemP;

        /*for (int i = 0; i < itemEntry->StateValues.Num(); i++)
        {
            auto& StateValue = itemEntry->StateValues.Get(i, FFortItemEntryStateValue::Size());

            if (StateValue.StateType != 2)
                continue;

            StateValue.IntValue = 0;
        }*/

        itemEntry->Count -= max(Count, 0);
        if (Count < 0 || itemEntry->Count <= 0 || bForceRemoval)
        {
            if (Item->ItemEntry.ItemDefinition->HasbPersistInInventoryWhenFinalStackEmpty() && Item->ItemEntry.ItemDefinition->bPersistInInventoryWhenFinalStackEmpty && Count > 0)
            {
                auto OtherStack = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& item)
                { return item.ItemDefinition == Item->ItemEntry.ItemDefinition && item.ItemGuid != ItemGuid; }, FFortItemEntry::Size());

                if (!OtherStack)
                {
                    /*for (int i = 0; i < itemEntry->StateValues.Num(); i++)
                    {
                        auto& StateValue = itemEntry->StateValues.Get(i, FFortItemEntryStateValue::Size());

                        if (StateValue.StateType != 2)
                            continue;

                        StateValue.IntValue = 0;
                        break;
                    }*/

                    Item->ItemEntry.Count = itemEntry->Count;
                    PlayerController->WorldInventory->UpdateEntry(*itemEntry);
                    Item->ItemEntry.bIsDirty = true;
                }
                else
                    PlayerController->WorldInventory->Remove(ItemGuid);
            }
            else
                PlayerController->WorldInventory->Remove(ItemGuid);
        }
        else
        {
            /*for (int i = 0; i < itemEntry->StateValues.Num(); i++)
            {
                auto& StateValue = itemEntry->StateValues.Get(i, FFortItemEntryStateValue::Size());

                if (StateValue.StateType != 2)
                    continue;

                StateValue.IntValue = 0;
                break;
            }*/

            Item->ItemEntry.Count = itemEntry->Count;
            PlayerController->WorldInventory->UpdateEntry(*itemEntry);
            Item->ItemEntry.bIsDirty = true;
        }

        return true;
    }

    return false;
}

void SetLoadedAmmo(UFortWorldItem* Item, int LoadedAmmo)
{
    if (!Item)
        return;

    auto OwningController = Item->GetOwningController();
    auto PlayerController = (OwningController && OwningController->IsA<AFortPlayerControllerAthena>()) ? (AFortPlayerControllerAthena*)OwningController : nullptr;
    if (!PlayerController || !PlayerController->WorldInventory)
    {
        Item->ItemEntry.LoadedAmmo = LoadedAmmo;
        Item->ItemEntry.bIsDirty = true;
        return;
    }

    // PlayerController->WorldInventory->UpdateEntry(Item->ItemEntry);
    auto repEnt = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& item) { return item.ItemGuid == Item->ItemEntry.ItemGuid; }, FFortItemEntry::Size());
    if (!repEnt)
    {
        Item->ItemEntry.LoadedAmmo = LoadedAmmo;
        Item->ItemEntry.bIsDirty = true;
        return;
    }

    repEnt->LoadedAmmo = LoadedAmmo;
    Item->ItemEntry.LoadedAmmo = LoadedAmmo;
    PlayerController->WorldInventory->UpdateEntry(*repEnt);
    Item->ItemEntry.bIsDirty = true;
}

void SetPhantomReserveAmmo(UFortWorldItem* Item, unsigned int PhantomReserveAmmo)
{
    if (!Item)
        return;

    auto OwningController = Item->GetOwningController();
    auto PlayerController = (OwningController && OwningController->IsA<AFortPlayerControllerAthena>()) ? (AFortPlayerControllerAthena*)OwningController : nullptr;
    if (!PlayerController || !PlayerController->WorldInventory)
    {
        Item->ItemEntry.PhantomReserveAmmo = PhantomReserveAmmo;
        Item->ItemEntry.bIsDirty = true;
        return;
    }

    // PlayerController->WorldInventory->UpdateEntry(Item->ItemEntry);
    auto repEnt = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& item) { return item.ItemGuid == Item->ItemEntry.ItemGuid; }, FFortItemEntry::Size());
    if (!repEnt)
    {
        Item->ItemEntry.PhantomReserveAmmo = PhantomReserveAmmo;
        Item->ItemEntry.bIsDirty = true;
        return;
    }

    repEnt->PhantomReserveAmmo = PhantomReserveAmmo;
    Item->ItemEntry.PhantomReserveAmmo = PhantomReserveAmmo;

    PlayerController->WorldInventory->UpdateEntry(*repEnt);
    Item->ItemEntry.bIsDirty = true;
}

static FFortItemEntry* FindRepEntryCH5(UFortWorldItem* Item, AFortInventory*& Inventory)
{
    auto OwningController = Item->GetOwningController();
    auto PlayerController = OwningController && OwningController->IsA<AFortPlayerControllerAthena>() ? (AFortPlayerControllerAthena*)OwningController : nullptr;
    if (!PlayerController || !PlayerController->WorldInventory)
        return nullptr;
    Inventory = PlayerController->WorldInventory;
    return Inventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& Entry) { return Entry.ItemGuid == Item->ItemEntry.ItemGuid; }, FFortItemEntry::Size());
}

static bool SetLoadedAmmoCH5(UFortWorldItem* Item, int LoadedAmmo)
{
    if (!Item)
        return false;
    Item->ItemEntry.LoadedAmmo = LoadedAmmo;
    AFortInventory* Inventory = nullptr;
    auto RepEntry = FindRepEntryCH5(Item, Inventory);
    if (RepEntry)
    {
        RepEntry->LoadedAmmo = LoadedAmmo;
        Inventory->Inventory.MarkItemDirty(*RepEntry);
        Inventory->ForceNetUpdate();
    }
    static int Logged = 0;
    if (Logged++ < 15)
        BORON_LOG("[Boron][Ammo] SetLoadedAmmo item=%p ammo=%d rep=%p\n", (void*)Item, LoadedAmmo, (void*)RepEntry);
    return true;
}

static bool SetPhantomReserveAmmoCH5(UFortWorldItem* Item, unsigned int PhantomReserveAmmo)
{
    if (!Item)
        return false;
    Item->ItemEntry.PhantomReserveAmmo = PhantomReserveAmmo;
    AFortInventory* Inventory = nullptr;
    if (auto RepEntry = FindRepEntryCH5(Item, Inventory))
    {
        RepEntry->PhantomReserveAmmo = PhantomReserveAmmo;
        Inventory->Inventory.MarkItemDirty(*RepEntry);
        Inventory->ForceNetUpdate();
    }
    return true;
}

void SpawnPickup_(UObject* Object, FFrame& Stack, AFortPickupAthena** Ret)
{
    UFortItemDefinition* ItemDefinition;
    int32 NumberToSpawn;
    AFortPlayerPawnAthena* TriggeringPawn;
    FVector Position;
    FVector Direction;
    Stack.StepCompiledIn(&ItemDefinition);
    Stack.StepCompiledIn(&NumberToSpawn);
    Stack.StepCompiledIn(&TriggeringPawn);
    Stack.StepCompiledIn(&Position);
    Stack.StepCompiledIn(&Direction);
    Stack.IncrementCode();

    *Ret = AFortInventory::SpawnPickup(Position, ItemDefinition, NumberToSpawn, ItemDefinition->IsA<UFortWeaponItemDefinition>() ? AFortInventory::GetStats((UFortWeaponItemDefinition*)ItemDefinition)->ClipSize : 0,
                                       EFortPickupSourceTypeFlag::GetOther(), EFortPickupSpawnSource::GetSupplyDrop());
}

void RemoveInventoryStateValue()
{
    printf("Sup\n");
}

void SetInventoryStateValue()
{
    printf("Sup2\n");
}

static void (*GivePickupToOG)(AFortPickupAthena*, UObject*, bool) = nullptr;
static void GivePickupTo(AFortPickupAthena* Pickup, UObject* OwnerInterface, bool bDestroyAfterPickup)
{
    static int n = 0;
    int before = -1, after = -1;

    AFortPlayerControllerAthena* PC = nullptr;

    if (Pickup && Pickup->PickupLocationData.HasPickupTarget())
    {
        auto Target = Pickup->PickupLocationData.PickupTarget;

        if (Target && Target->Controller)
            PC = (AFortPlayerControllerAthena*)Target->Controller;
    }

    if (PC && PC->WorldInventory)
        before = PC->WorldInventory->Inventory.ReplicatedEntries.Num();

    if (PC && PC->WorldInventory && Pickup && !Pickup->bPickedUp && Pickup->PrimaryPickupItemEntry.ItemDefinition)
    {
        PC->WorldInventory->GiveItem(Pickup->PrimaryPickupItemEntry);
        PC->WorldInventory->SetRequiresUpdate();
        after = PC->WorldInventory->Inventory.ReplicatedEntries.Num();
    }

    if (Utils::LogBudget(n, 25, "[Pickup] GivePickupTo"))
        BORON_LOG("[Boron][Pickup] GivePickupTo #%d pickup=%p PC=%p def=%p count=%d entries %d -> %d\n",
               n, (void*)Pickup, (void*)PC,
               (void*)(Pickup ? Pickup->PrimaryPickupItemEntry.ItemDefinition : nullptr),
               Pickup ? Pickup->PrimaryPickupItemEntry.Count : -1, before, after);

    return GivePickupToOG(Pickup, OwnerInterface, bDestroyAfterPickup);
}

void AFortInventory::PostLoadHook()
{
    SetPickupItems = FindSetPickupItems();
    OnItemInstanceAddedVft = FindOnItemInstanceAddedVft();
    ClearAbility_ = FindClearAbility();

    if (VersionInfo.EngineVersion >= 5.4)
        BORON_LOG("[Boron][Pickup] SetPickupItems=0x%llX RemoveInventoryItem=0x%llX\n",
               (unsigned long long)SetPickupItems, (unsigned long long)FindRemoveInventoryItem());

    if (VersionInfo.EngineVersion >= 5.4)
    {
        auto GivePickupToFn = AFortPickupAthena::GetDefaultObj()->GetFunction("GivePickupTo");

        BORON_LOG("[Boron][Pickup] GivePickupTo UFunction=%p vtIdx=%d\n", (void*)GivePickupToFn,
               GivePickupToFn ? (int)GivePickupToFn->GetVTableIndex() : -1);

        if (GivePickupToFn)
            Hooking::Hook<AFortPickupAthena>(GivePickupToFn->GetVTableIndex(), GivePickupTo, GivePickupToOG);
    }

    Hooking::Hook(FindRemoveInventoryItem(), RemoveInventoryItem);
    // need to see if these are used
    // Hooking::Hook(FindRemoveInventoryStateValue(), RemoveInventoryStateValue);
    // Hooking::Hook(FindSetInventoryStateValue(), SetInventoryStateValue);

    auto SetOwningInventory = Memcury::Scanner::FindPattern("48 85 D2 74 ? 80 BA ? ? ? ? ? 75 ? 48 89 91").Get();
    if (!SetOwningInventory)
        SetOwningInventory = Memcury::Scanner::FindPattern("48 83 EC ? 48 85 D2 74 ? 80 BA ? ? ? ? ? 75 ? 48 81 C1").Get();
    if (!SetOwningInventory)
        SetOwningInventory = Memcury::Scanner::FindPattern("48 85 D2 74 ? 48 89 5C 24 ? 57 48 83 EC ? 48 8B F9 48 8B DA 48 8B CA E8 ? ? ? ? 83 F8 ? 75").Get();

    if (SetOwningInventory)
    {
        auto WorldItemVft = UFortWorldItem::GetDefaultObj()->Vft;
        int SetOwningInventoryIdx = 0;

        for (int i = 0; i < 0x200; i++)
        {
            if (WorldItemVft[i] == (void*)SetOwningInventory)
            {
                SetOwningInventoryIdx = i;
                break;
            }
        }

        if (SetOwningInventoryIdx)
        {
            auto HasPhantomReserveAmmo = FFortItemEntry::HasPhantomReserveAmmo();

            Hooking::Hook<UFortWorldItem>(uint32(SetOwningInventoryIdx - (HasPhantomReserveAmmo ? (VersionInfo.EngineVersion < 4.27 ? 2 : 3) : 1)), SetLoadedAmmo);
            if (HasPhantomReserveAmmo)
                Hooking::Hook<UFortWorldItem>(uint32(SetOwningInventoryIdx - (VersionInfo.EngineVersion < 4.27 ? 1 : 2)), SetPhantomReserveAmmo);
        }
    }

    if (!SetOwningInventory && !Offsets::Is3400() && (Offsets::FortniteCL == 38202817 || Offsets::Is3300() || Offsets::FortniteCL == 39768313))
    {
        Hooking::Hook<UFortWorldItem>(uint32(0xC4), SetLoadedAmmoCH5);
        Hooking::Hook<UFortWorldItem>(uint32(0xC5), SetPhantomReserveAmmoCH5);
    }
    else if (!SetOwningInventory && Offsets::IsItemShape34())
    {
        Hooking::Hook<UFortWorldItem>(uint32(0xC1), SetLoadedAmmoCH5);
        Hooking::Hook<UFortWorldItem>(uint32(0xC2), SetPhantomReserveAmmoCH5);
    }

    Hooking::ExecHook(DefaultObjImpl("FortAthenaSupplyDrop")->GetFunction("SpawnPickup"), SpawnPickup_);
}
