#include "pch.h"
#include "../Public/FortKismetLibrary.h"
#include "../Public/FortInventory.h"
#include "../Public/FortLootPackage.h"
#include "../Public/FortPlayerControllerAthena.h"

bool bHasbPickupOnlyRelevantToOwner = false;
bool bHasbToss = false;
bool bHasbRandomRotation = false;
bool bHasbBlockedFromAutoPickup = false;
bool bHasPickupInstigatorHandle2 = false;
bool bHasSourceType = false;
bool bHasSource = false;
bool bHasOptionalOwnerPC = false;

void UFortKismetLibrary::K2_SpawnPickupInWorld(UObject* Object, FFrame& Stack, AFortPickupAthena** Ret)
{
    class UObject* WorldContextObject;
    class UFortItemDefinition* ItemDefinition;
    int32 NumberToSpawn;
    FVector Position;
    FVector Direction;
    int32 OverrideMaxStackCount;
    bool bToss = true;
    bool bRandomRotation = true;
    bool bBlockedFromAutoPickup = false;
    int32 PickupInstigatorHandle = 0;
    uint8 SourceType = 0;
    uint8 Source = 0;
    class AFortPlayerControllerAthena* OptionalOwnerPC = nullptr;
    bool bPickupOnlyRelevantToOwner = false;
    Stack.StepCompiledIn(&WorldContextObject);
    Stack.StepCompiledIn(&ItemDefinition);
    Stack.StepCompiledIn(&NumberToSpawn);
    Stack.StepCompiledIn(&Position);
    Stack.StepCompiledIn(&Direction);
    Stack.StepCompiledIn(&OverrideMaxStackCount);
    if (bHasbToss)
        Stack.StepCompiledIn(&bToss);
    if (bHasbRandomRotation)
        Stack.StepCompiledIn(&bRandomRotation);
    if (bHasbBlockedFromAutoPickup)
        Stack.StepCompiledIn(&bBlockedFromAutoPickup);
    if (bHasPickupInstigatorHandle2)
        Stack.StepCompiledIn(&PickupInstigatorHandle);
    if (bHasSourceType)
        Stack.StepCompiledIn(&SourceType);
    if (bHasSource)
        Stack.StepCompiledIn(&Source);
    if (bHasOptionalOwnerPC)
        Stack.StepCompiledIn(&OptionalOwnerPC);
    if (bHasbPickupOnlyRelevantToOwner)
        Stack.StepCompiledIn(&bPickupOnlyRelevantToOwner);
    Stack.IncrementCode();

    *Ret = AFortInventory::SpawnPickup(Position, ItemDefinition, NumberToSpawn, 0, SourceType, Source, OptionalOwnerPC ? OptionalOwnerPC->MyFortPawn : nullptr, bToss, bRandomRotation);
}

bool bHasItemVariantGuid2 = false;
bool bHasItemLevel = false;
bool bHasPickupInstigatorHandle = false;
bool bHasbUseItemPickupAnalyticEvent = false;
bool bHasWeaponAmmoOverride = false;
void UFortKismetLibrary::GiveItemToInventoryOwner(UObject* Object, FFrame& Stack)
{
    TScriptInterface<class IFortInventoryOwnerInterface> InventoryOwner;
    UFortItemDefinition* ItemDefinition;
    FGuid ItemVariantGuid;
    int32 NumberToGive;
    bool bNotifyPlayer;
    int32 ItemLevel = -1;
    int32 PickupInstigatorHandle = 0;
    bool bUseItemPickupAnalyticEvent = false;
    int32 WeaponAmmoOverride = -1;
    Stack.StepCompiledIn(&InventoryOwner);
    Stack.StepCompiledIn(&ItemDefinition);
    if (bHasItemVariantGuid2)
        Stack.StepCompiledIn(&ItemVariantGuid);
    Stack.StepCompiledIn(&NumberToGive);
    Stack.StepCompiledIn(&bNotifyPlayer);
    if (bHasItemLevel)
        Stack.StepCompiledIn(&ItemLevel);
    if (bHasPickupInstigatorHandle)
        Stack.StepCompiledIn(&PickupInstigatorHandle);
    if (bHasbUseItemPickupAnalyticEvent)
        Stack.StepCompiledIn(&bUseItemPickupAnalyticEvent);
    if (bHasWeaponAmmoOverride)
        Stack.StepCompiledIn(&WeaponAmmoOverride);
    Stack.IncrementCode();

    auto PlayerController = (AFortPlayerControllerAthena*)InventoryOwner.ObjectPointer;
    auto ItemEntry = AFortInventory::MakeItemEntry(ItemDefinition, NumberToGive, ItemLevel);
    if (WeaponAmmoOverride != -1)
        ItemEntry->LoadedAmmo = WeaponAmmoOverride;
    PlayerController->InternalPickup(ItemEntry);
    free(ItemEntry);
}

bool bHasItemVariantGuid = false;
bool bHasbForceRemoval = false;
static UFortItemDefinition* KeycardFallback(AFortPlayerControllerAthena* PlayerController, UFortItemDefinition* Wanted)
{
    std::string WantedName = Wanted->Name.ToString().c_str();
    if (WantedName.find("Keycard") == std::string::npos)
        return Wanted;
    if (PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry) { return entry.ItemDefinition == Wanted; }, FFortItemEntry::Size()))
        return Wanted;
    auto Held = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry)
        { return entry.ItemDefinition && std::string(entry.ItemDefinition->Name.ToString().c_str()).find("Keycard") != std::string::npos; }, FFortItemEntry::Size());
    if (!Held)
        return Wanted;
    return (UFortItemDefinition*)Held->ItemDefinition;
}

void UFortKismetLibrary::K2_RemoveItemFromPlayer(UObject* Context, FFrame& Stack, int32* Ret)
{
    AFortPlayerControllerAthena* PlayerController;
    UFortItemDefinition* ItemDefinition;
    FGuid ItemVariantGuid{};
    int32 AmountToRemove;
    bool bForceRemoval = false;
    Stack.StepCompiledIn(&PlayerController);
    Stack.StepCompiledIn(&ItemDefinition);
    if (bHasItemVariantGuid)
        Stack.StepCompiledIn(&ItemVariantGuid);
    Stack.StepCompiledIn(&AmountToRemove);
    if (bHasbForceRemoval)
        Stack.StepCompiledIn(&bForceRemoval);
    Stack.IncrementCode();

    if (!PlayerController || !ItemDefinition)
    {
        *Ret = 0;
        return;
    }
    printf(__FUNCTION__ " %s %d\n", ItemDefinition->Name.ToString().c_str(), AmountToRemove);
    ItemDefinition = KeycardFallback(PlayerController, ItemDefinition);

    auto ItemP = PlayerController->WorldInventory->Inventory.ItemInstances.Search([&](UFortWorldItem* entry) { return entry->ItemEntry.ItemDefinition == ItemDefinition; });
    auto itemEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry) { return entry.ItemDefinition == ItemDefinition; }, FFortItemEntry::Size());
    if (!ItemP)
    {
        *Ret = 0;
        return;
    }
    auto Item = *ItemP;

    auto RemoveCount = max(AmountToRemove, 0);
    itemEntry->Count -= RemoveCount;

    if (AmountToRemove < 0 || itemEntry->Count <= 0)
    {
        RemoveCount += itemEntry->Count;
        PlayerController->WorldInventory->Remove(itemEntry->ItemGuid);
    }
    else
    {
        Item->ItemEntry.Count = itemEntry->Count;
        PlayerController->WorldInventory->UpdateEntry(*itemEntry);
        Item->ItemEntry.bIsDirty = true;
    }

    *Ret = RemoveCount;
}

void UFortKismetLibrary::K2_RemoveItemFromPlayerByGuid(UObject* Context, FFrame& Stack, int32* Ret)
{
    class AFortPlayerControllerAthena* PlayerController;
    struct FGuid ItemGuid;
    int32 AmountToRemove;
    bool bForceRemoval;
    Stack.StepCompiledIn(&PlayerController);
    Stack.StepCompiledIn(&ItemGuid);
    Stack.StepCompiledIn(&AmountToRemove);
    Stack.StepCompiledIn(&bForceRemoval);
    Stack.IncrementCode();

    auto ItemP = PlayerController->WorldInventory->Inventory.ItemInstances.Search([&](UFortWorldItem* entry) { return entry->ItemEntry.ItemGuid == ItemGuid; });
    auto itemEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry) { return entry.ItemGuid == ItemGuid; }, FFortItemEntry::Size());

    if (!ItemP)
    {
        *Ret = 0;
        return;
    }
    auto Item = *ItemP;

    auto RemoveCount = max(AmountToRemove, 0);
    itemEntry->Count -= RemoveCount;

    if (AmountToRemove < 0 || itemEntry->Count <= 0)
    {
        RemoveCount += itemEntry->Count;
        PlayerController->WorldInventory->Remove(itemEntry->ItemGuid);
    }
    else
    {
        Item->ItemEntry.Count = itemEntry->Count;
        PlayerController->WorldInventory->UpdateEntry(*itemEntry);
        Item->ItemEntry.bIsDirty = true;
    }

    *Ret = RemoveCount;
    return;
}

void UFortKismetLibrary::SpawnItemVariantPickupInWorld(UObject* Object, FFrame& Stack, AFortPickupAthena** Ret)
{
    UObject* WorldContextObject;
    FSpawnItemVariantParams Params;

    Stack.StepCompiledIn(&WorldContextObject);
    Stack.StepCompiledIn(&Params);
    Stack.IncrementCode();

    *Ret = AFortInventory::SpawnPickup(FSpawnItemVariantParams::HasPosition() ? Params.Position : Params.position, Params.WorldItemDefinition, Params.NumberToSpawn, 0, Params.SourceType, Params.Source, nullptr,
                                       Params.bToss, Params.bRandomRotation);
}

bool bHasOptionalLootTags = false;
bool bHasWorldContextObject2 = false;
void UFortKismetLibrary::PickLootDrops(UObject* Object, FFrame& Stack, bool* Ret)
{
    UObject* WorldContextObject;
    FName TierGroupName;
    int32 WorldLevel;
    int32 ForcedLootTier;
    FGameplayTagContainer OptionalLootTags{};

    if (bHasWorldContextObject2)
        Stack.StepCompiledIn(&WorldContextObject);
    auto& OutLootToDrop = Stack.StepCompiledInRef<TArray<FFortItemEntry>>();
    Stack.StepCompiledIn(&TierGroupName);
    Stack.StepCompiledIn(&WorldLevel);
    Stack.StepCompiledIn(&ForcedLootTier);
    if (bHasOptionalLootTags)
        Stack.StepCompiledIn(&OptionalLootTags);
    Stack.IncrementCode();

    TArray<FFortItemEntry*> LootDrops{};

    if (wcsstr(FConfig::Playlist, L"/FigmentPlaylists/") && strstr(TierGroupName.ToString().c_str(), "WadStash"))
    {
        *Ret = false;
        return;
    }

    UFortLootPackage::ChooseLootForContainer(LootDrops, TierGroupName, ForcedLootTier, WorldLevel);

    for (auto& LootDrop : LootDrops)
    {
        OutLootToDrop.Add(*LootDrop, FFortItemEntry::Size());
        free(LootDrop);
    }

    *Ret = LootDrops.Num() > 0;
}

void UFortKismetLibrary::K2_SpawnPickupInWorldWithClassAndItemEntry(UObject* Context, FFrame& Stack, AFortPickupAthena** Ret)
{
    UObject* WorldContextObject;
    auto Entry = (FFortItemEntry*)malloc(FFortItemEntry::Size());
    memset(Entry, 0, FFortItemEntry::Size());
    TSubclassOf<AFortPickupAthena> PickupClass;
    FVector Position;
    FVector Direction;
    int32 OverrideMaxStackCount;
    bool bToss;
    bool bRandomRotation;
    bool bBlockedFromAutoPickup;
    uint8_t SourceType;
    uint8_t Source;
    class AFortPlayerControllerAthena* OptionalOwnerPC;
    bool bPickupOnlyRelevantToOwner;

    Stack.StepCompiledIn(&WorldContextObject);
    Stack.StepCompiledIn(Entry);
    Stack.StepCompiledIn(&PickupClass);
    Stack.StepCompiledIn(&Position);
    Stack.StepCompiledIn(&Direction);
    Stack.StepCompiledIn(&OverrideMaxStackCount);
    Stack.StepCompiledIn(&bToss);
    Stack.StepCompiledIn(&bRandomRotation);
    Stack.StepCompiledIn(&bBlockedFromAutoPickup);
    Stack.StepCompiledIn(&SourceType);
    Stack.StepCompiledIn(&Source);
    Stack.StepCompiledIn(&OptionalOwnerPC);
    Stack.StepCompiledIn(&bPickupOnlyRelevantToOwner);
    Stack.IncrementCode();

    *Ret = AFortInventory::SpawnPickup(Position, Entry->ItemDefinition, Entry->Count, Entry->Level, SourceType, Source, OptionalOwnerPC ? OptionalOwnerPC->MyFortPawn : nullptr, bToss, bRandomRotation);
    free(Entry);
}

class ABuildingWall : public AActor
{
public:
    UCLASS_COMMON_MEMBERS(ABuildingWall);

    DEFINE_BITFIELD_PROP(bDoorOpen);

    DEFINE_FUNC(OnRep_bDoorOpen, void);
};

auto SetIsDoorOpen = (void (*)(AActor*, uint8_t, AFortPlayerPawnAthena*)) nullptr;
void UFortKismetLibrary::OpenActor_(UObject* Context, FFrame& Stack)
{
    AActor* OpenableInterfaceActor;
    AFortPlayerControllerAthena* OptionalControllerInstigator;
    bool bRequestFastOpen = false;

    Stack.StepCompiledIn(&OpenableInterfaceActor);
    Stack.StepCompiledIn(&OptionalControllerInstigator);
    Stack.StepCompiledIn(&bRequestFastOpen);
    Stack.IncrementCode();

    if (SetIsDoorOpen && OpenableInterfaceActor->IsA<ABuildingWall>())
        SetIsDoorOpen(OpenableInterfaceActor, bRequestFastOpen ? 1 : 0, OptionalControllerInstigator ? OptionalControllerInstigator->Pawn : nullptr);
    else
        return callOG(UFortKismetLibrary::GetDefaultObj(), Stack.GetCurrentNativeFunction(), OpenActor, OpenableInterfaceActor, OptionalControllerInstigator, bRequestFastOpen);
}

static bool (*OpenActorNativeOG)(AActor*, AFortPlayerControllerAthena*, bool) = nullptr;
static bool OpenActorNative(AActor* OpenableInterfaceActor, AFortPlayerControllerAthena* OptionalControllerInstigator, bool bRequestFastOpen)
{
    if (SetIsDoorOpen && OpenableInterfaceActor && OpenableInterfaceActor->IsA<ABuildingWall>())
    {
        SetIsDoorOpen(OpenableInterfaceActor, bRequestFastOpen ? 1 : 0, OptionalControllerInstigator ? OptionalControllerInstigator->Pawn : nullptr);
        return true;
    }

    return OpenActorNativeOG(OpenableInterfaceActor, OptionalControllerInstigator, bRequestFastOpen);
}

void UFortKismetLibrary::CloseActor_(UObject* Context, FFrame& Stack)
{
    AActor* OpenableInterfaceActor;
    AFortPlayerControllerAthena* OptionalControllerInstigator;

    Stack.StepCompiledIn(&OpenableInterfaceActor);
    Stack.StepCompiledIn(&OptionalControllerInstigator);
    Stack.IncrementCode();

    if (SetIsDoorOpen && OpenableInterfaceActor->IsA<ABuildingWall>())
        SetIsDoorOpen(OpenableInterfaceActor, 3, OptionalControllerInstigator ? OptionalControllerInstigator->Pawn : nullptr);
    else
        return callOG(UFortKismetLibrary::GetDefaultObj(), Stack.GetCurrentNativeFunction(), CloseActor, OpenableInterfaceActor, OptionalControllerInstigator);
}

int32 RemoveItemFromPlayer(AFortPlayerControllerAthena* PlayerController, UFortItemDefinition* ItemDefinition, int32 AmountToRemove, bool bForceRemoval)
{
    if (!PlayerController || !PlayerController->WorldInventory || !ItemDefinition)
        return 0;

    printf(__FUNCTION__ " %s %d\n", ItemDefinition->Name.ToString().c_str(), AmountToRemove);
    ItemDefinition = KeycardFallback(PlayerController, ItemDefinition);

    auto ItemP = PlayerController->WorldInventory->Inventory.ItemInstances.Search([&](UFortWorldItem* entry) { return entry->ItemEntry.ItemDefinition == ItemDefinition; });
    auto itemEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry) { return entry.ItemDefinition == ItemDefinition; }, FFortItemEntry::Size());
    if (!ItemP)
        return 0;

    auto Item = *ItemP;

    auto RemoveCount = max(AmountToRemove, 0);
    itemEntry->Count -= RemoveCount;

    if (AmountToRemove < 0 || itemEntry->Count <= 0)
    {
        RemoveCount += itemEntry->Count;
        PlayerController->WorldInventory->Remove(itemEntry->ItemGuid);
    }
    else
    {
        Item->ItemEntry.Count = itemEntry->Count;
        PlayerController->WorldInventory->UpdateEntry(*itemEntry);
        Item->ItemEntry.bIsDirty = true;
    }

    return RemoveCount;
}

void UFortKismetLibrary::Hook()
{
    auto K2_SpawnPickupInWorldFn = GetDefaultObj()->GetFunction("K2_SpawnPickupInWorld");
    if (K2_SpawnPickupInWorldFn)
        for (auto& Param : K2_SpawnPickupInWorldFn->GetParamsNamed().NameOffsetMap)
        {
            if (Param.Name == "bPickupOnlyRelevantToOwner")
                bHasbPickupOnlyRelevantToOwner = true;
            else if (Param.Name == "bToss")
                bHasbToss = true;
            else if (Param.Name == "bRandomRotation")
                bHasbRandomRotation = true;
            else if (Param.Name == "bBlockedFromAutoPickup")
                bHasbBlockedFromAutoPickup = true;
            else if (Param.Name == "PickupInstigatorHandle")
                bHasPickupInstigatorHandle2 = true;
            else if (Param.Name == "SourceType")
                bHasSourceType = true;
            else if (Param.Name == "Source")
                bHasSource = true;
            else if (Param.Name == "OptionalOwnerPC")
                bHasOptionalOwnerPC = true;
        }
    if (!FFortItemEntry::HasCount())
    {
        BORON_LOG("[Boron][CH6Inv] ItemizationCore item layout -> pickup/loot/give kismet functions left native\n");
        return;
    }

    Hooking::ExecHook(K2_SpawnPickupInWorldFn, K2_SpawnPickupInWorld);

    Hooking::ExecHook(GetDefaultObj()->GetFunction("K2_SpawnPickupInWorldWithClassAndItemEntry"), K2_SpawnPickupInWorldWithClassAndItemEntry);

    Hooking::ExecHook(GetDefaultObj()->GetFunction("SpawnItemVariantPickupInWorld"), SpawnItemVariantPickupInWorld);

    auto PickLootDropsFn = GetDefaultObj()->GetFunction("PickLootDrops");

    if (PickLootDropsFn)
        for (auto& Param : PickLootDropsFn->GetParamsNamed().NameOffsetMap)
        {
            if (Param.Name == "OptionalLootTags")
                bHasOptionalLootTags = true;
            else if (Param.Name == "WorldContextObject")
                bHasWorldContextObject2 = true;
        }
    Hooking::ExecHook(PickLootDropsFn, PickLootDrops);
}

void UFortKismetLibrary::PostLoadHook()
{
    auto GiveItemToInventoryOwnerFn = GetDefaultObj()->GetFunction("GiveItemToInventoryOwner");
    if (GiveItemToInventoryOwnerFn)
        for (auto& Param : GiveItemToInventoryOwnerFn->GetParamsNamed().NameOffsetMap)
        {
            if (Param.Name == "ItemVariantGuid")
                bHasItemVariantGuid2 = true;
            else if (Param.Name == "ItemLevel")
                bHasItemLevel = true;
            else if (Param.Name == "PickupInstigatorHandle")
                bHasPickupInstigatorHandle = true;
            else if (Param.Name == "bUseItemPickupAnalyticEvent")
                bHasbUseItemPickupAnalyticEvent = true;
            else if (Param.Name == "WeaponAmmoOverride")
                bHasWeaponAmmoOverride = true;
        }
    if (FFortItemEntry::HasCount())
        Hooking::ExecHook(GiveItemToInventoryOwnerFn, GiveItemToInventoryOwner);

    if (VersionInfo.FortniteVersion <= 16)
    {
        auto K2_RemoveItemFromPlayerFn = GetDefaultObj()->GetFunction("K2_RemoveItemFromPlayer");

        if (K2_RemoveItemFromPlayerFn)
        {
            auto RemoveItemFromPlayer_ = K2_RemoveItemFromPlayerFn->GetImpl();

            Hooking::Hook(RemoveItemFromPlayer_, RemoveItemFromPlayer);
        }
    }
    else
    {
        auto K2_RemoveItemFromPlayerFn = GetDefaultObj()->GetFunction("K2_RemoveItemFromPlayer");
        if (K2_RemoveItemFromPlayerFn)
            for (auto& Param : K2_RemoveItemFromPlayerFn->GetParamsNamed().NameOffsetMap)
            {
                if (Param.Name == "ItemVariantGuid")
                    bHasItemVariantGuid = true;
                else if (Param.Name == "bForceRemoval")
                    bHasbForceRemoval = true;
            }
        Hooking::ExecHook(K2_RemoveItemFromPlayerFn, K2_RemoveItemFromPlayer);
    }

    Hooking::ExecHook(GetDefaultObj()->GetFunction("K2_RemoveItemFromPlayerByGuid"), K2_RemoveItemFromPlayerByGuid);

    if (VersionInfo.FortniteVersion < 32)
    {
        SetIsDoorOpen = decltype(SetIsDoorOpen)(FindSetIsDoorOpen());
        Hooking::ExecHook(GetDefaultObj()->GetFunction("OpenActor"), OpenActor_, OpenActor_OG);
        Hooking::ExecHook(GetDefaultObj()->GetFunction("CloseActor"), CloseActor_, CloseActor_OG);
    }
    else
    {
        uint64 SetIsDoorOpenRva = Offsets::FortniteCL == 37770125 ? 0x935F1C4 : Offsets::FortniteCL == 38202817 ? 0x955C49C : Offsets::Is3300() ? Offsets::Cl3300(0x987CAE8) : Offsets::FortniteCL == 39768313 ? 0xC032188 : Offsets::FortniteCL == 41753727 ? 0xCF8825C : Offsets::FortniteCL == 41588354 ? 0xC62CE48 : 0;
        uint64 OpenActorRva = Offsets::FortniteCL == 37770125 ? 0x8C59700 : Offsets::FortniteCL == 38202817 ? 0x8E47384 : Offsets::Is3300() ? Offsets::Cl3300(0x91135DC) : Offsets::FortniteCL == 39768313 ? 0xB7F1BAC : Offsets::FortniteCL == 41753727 ? 0xC767B58 : Offsets::FortniteCL == 41588354 ? 0xBDDECB8 : 0;

        if (SetIsDoorOpenRva && OpenActorRva)
        {
            auto Base = Memcury::PE::GetModuleBase();
            SetIsDoorOpen = decltype(SetIsDoorOpen)(Base + SetIsDoorOpenRva);
            Hooking::Hook(Base + OpenActorRva, OpenActorNative, OpenActorNativeOG);
            Hooking::ExecHook(GetDefaultObj()->GetFunction("CloseActor"), CloseActor_, CloseActor_OG);
            BORON_LOG("[Boron][Door] native OpenActor hook rva=0x%llX SetIsDoorOpen rva=0x%llX\n", OpenActorRva, SetIsDoorOpenRva);
        }
    }
}
