#include "pch.h"

#include <iostream>
#include <thread>
#include <chrono>
#include <fstream>


#include "../Public/FortPlayerControllerAthena.h"
void ApplyGFPPlayerAttributesCH6(AActor* InventoryOwner);
#include "../../Erbium/Plugins/CrashReporter/Public/CrashReporter.h"
#include "../../Erbium/Public/Configuration.h"
#include "../../Erbium/Public/Events.h"
#include "../../Erbium/Public/GUI.h"
#include "../../Erbium/Public/Conversation.h"
#include "../../Erbium/Public/WeaponUpgrade.h"
#include "../../Erbium/Public/ItemAliases.h"
#include "../../Erbium/Public/LateGame.h"
#include "../Public/BattleRoyaleGamePhaseLogic.h"
#include "../Public/BuildingItemCollectorActor.h"
#include "../Public/BuildingSMActor.h"
#include "../Public/FortAthenaCreativePortal.h"
#include "../Public/FortGameMode.h"
#include "../Public/FortAthenaMutator.h"
#include "../Public/FortKismetLibrary.h"
#include "../Public/FortLootPackage.h"
#include "../Public/FortPhysicsPawn.h"
#include "../Public/FortWeapon.h"
#include "../Public/FortWeaponMods.h"

//#include "../Public/FortPlayerPawnAthena.h"

static void GiveLateGameShield(AFortPlayerPawnAthena* Pawn)
{
    if (!Pawn)
        return;
    static auto SetShieldFn = Pawn->GetFunction("SetShield");
    if (SetShieldFn)
    {
        Pawn->SetShield(100.f);
        return;
    }
    auto HealthSet = Pawn->HasHealthSet() ? Pawn->HealthSet : nullptr;
    if (!HealthSet || !HealthSet->HasCurrentShield())
        return;
    auto& Shield = HealthSet->CurrentShield;
    float Max = Shield.Maximum > 0 ? Shield.Maximum : 100.f;
    auto Raw = (uint8_t*)&Shield;
    *(float*)(Raw + 8) = Max;
    *(float*)(Raw + 12) = Max;
    HealthSet->OnRep_CurrentShield();
    *(float*)(Raw + 8) = Max;
    *(float*)(Raw + 12) = Max;
    BORON_LOG("[Boron][LateGame] shield set via HealthSet: base=%.0f cur=%.0f max=%.0f hasBase=%d hasCur=%d\n", (double)*(float*)(Raw + 8), (double)*(float*)(Raw + 12), (double)Shield.Maximum,
              (int)FFortGameplayAttributeData::HasBaseValue(), (int)FFortGameplayAttributeData::HasCurrentValue());
}

void AFortPlayerControllerAthena::GetPlayerViewPoint(AFortPlayerControllerAthena* PlayerController, FVector& Loc, FRotator& Rot)
{
    if (auto ViewTarget = PlayerController->GetViewTarget())
    {
        ViewTarget->GetActorEyesViewPoint(&Loc, &Rot);
        return;
    }

    return GetPlayerViewPointOG(PlayerController, Loc, Rot);
}

int64* CH6StackSize(FFortItemEntry* Entry);
extern uint64_t ApplyCharacterCustomization;
uint64_t InitializePlayerGameplayAbilities_;
static uint32_t gLastExecCode = 0;
static uint64_t gLastExecFaultAddr = 0;
static uint64_t gLastExecFaultOp = 0;
static uint64_t gLastExecStack[10] = {};
static int gLastExecStackN = 0;

static int ExecFilter(EXCEPTION_POINTERS* ep)
{
    gLastExecCode = ep->ExceptionRecord->ExceptionCode;
    gLastExecFaultAddr = (uint64_t)ep->ExceptionRecord->ExceptionAddress;
    gLastExecFaultOp = ep->ExceptionRecord->NumberParameters >= 2 ? (uint64_t)ep->ExceptionRecord->ExceptionInformation[1] : 0;

    gLastExecStackN = 0;
    CONTEXT ctx = *ep->ContextRecord;
    if (!ctx.Rip && ctx.Rsp)
    {
        ctx.Rip = *(DWORD64*)ctx.Rsp;
        ctx.Rsp += 8;
    }
    while (gLastExecStackN < 10 && ctx.Rip)
    {
        gLastExecStack[gLastExecStackN++] = ctx.Rip;
        DWORD64 UnwindImageBase = 0;
        auto Entry = RtlLookupFunctionEntry(ctx.Rip, &UnwindImageBase, nullptr);
        if (!Entry)
            break;
        void* HandlerData = nullptr;
        DWORD64 EstablisherFrame = 0;
        RtlVirtualUnwind(UNW_FLAG_NHANDLER, UnwindImageBase, ctx.Rip, Entry, &ctx, &HandlerData, &EstablisherFrame, nullptr);
    }

    return EXCEPTION_EXECUTE_HANDLER;
}

static bool GuardedApplyCosmetics(void* Fn, AActor* PlayerState, AActor* Pawn)
{
    FCrashReporter::bSEHGuard = true;
    bool ok = true;
    gLastExecCode = 0;
    __try
    {
        ((void (*)(AActor*, AActor*, int))Fn)(PlayerState, Pawn, 0);
    }
    __except (ExecFilter(GetExceptionInformation()))
    {
        ok = false;
    }
    FCrashReporter::bSEHGuard = false;
    return ok;
}

static void EnsureQuickEditSettings(UObject* Component)
{
    if (*(float*)(__int64(Component) + 0xE4) != 0.f)
        return;
    auto GameState = (AFortGameStateAthena*)UWorld::GetWorld()->GameState;
    auto Playlist = GameState ? GameState->CurrentPlaylistInfo.BasePlaylist : nullptr;
    auto Fn = Component->GetFunction("HandlePlaylistDataReady");
    if (!Playlist || !Fn)
        return;
    struct
    {
        AFortGameStateAthena* GameState;
        const UFortPlaylistAthena* Playlist;
        FGameplayTagContainer Tags;
    } Params{ GameState, Playlist, Playlist->GameplayTagContainer };
    Component->ProcessEvent(Fn, &Params);
    BORON_LOG("[Boron][SimpleEdit] HandlePlaylistDataReady -> cached CanEnable=%.2f\n", *(float*)(__int64(Component) + 0xE4));
}

static void (*QuickEditServerSetEnabledOG)(UObject*, bool) = nullptr;
static void QuickEditServerSetEnabled(UObject* Component, bool bInEnabled)
{
    EnsureQuickEditSettings(Component);
    auto Before = *(uint8*)(__int64(Component) + 0x360);
    QuickEditServerSetEnabledOG(Component, bInEnabled);
    auto After = *(uint8*)(__int64(Component) + 0x360);
    auto Cached = *(float*)(__int64(Component) + 0xE4);
    auto CVar = *(int32*)(Memcury::PE::GetModuleBase() + 0x15F95988);
    bool bWant = Cached != 0.f && (CVar < 0 ? bInEnabled : CVar > 0);
    if (After != (uint8)bWant)
    {
        *(uint8*)(__int64(Component) + 0x360) = bWant;
        if (auto OnRep = Component->GetFunction("OnRep_Enabled"))
            Component->ProcessEvent(OnRep, nullptr);
    }
    BORON_LOG("[Boron][SimpleEdit] t=%.1f comp=%p ServerSetEnabled(%d) bEnabled %d -> %d -> %d cachedCanEnable=%.2f cvar=%d\n", (float)UGameplayStatics::GetTimeSeconds(UWorld::GetWorld()), Component, (int)bInEnabled, (int)Before, (int)After, (int)*(uint8*)(__int64(Component) + 0x360), Cached, CVar);
}

static std::string CrownHoldersPath()
{
    HMODULE Module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)&CrownHoldersPath, &Module);
    char Path[MAX_PATH]{};
    GetModuleFileNameA(Module, Path, MAX_PATH);
    std::string Dir = Path;
    return Dir.substr(0, Dir.find_last_of("\\/") + 1) + "CrownHolders.txt";
}

static std::vector<std::string>& CrownHolders()
{
    static std::vector<std::string> Holders;
    static bool bLoaded = false;
    if (!bLoaded)
    {
        bLoaded = true;
        std::ifstream In(CrownHoldersPath());
        std::string Line;
        while (std::getline(In, Line))
            if (!Line.empty())
                Holders.push_back(Line);
    }
    return Holders;
}

static void SaveCrownHolders()
{
    std::ofstream Out(CrownHoldersPath(), std::ios::trunc);
    for (auto& Name : CrownHolders())
        Out << Name << "\n";
}

static UObject* GetVictoryCrownComponent(AFortPlayerControllerAthena* PlayerController)
{
    static auto CrownComponentClass = FindClass("FortControllerComponent_VictoryCrowns");
    return CrownComponentClass && PlayerController ? (UObject*)PlayerController->GetComponentByClass(CrownComponentClass) : nullptr;
}

static bool HasVictoryCrown(AFortPlayerControllerAthena* PlayerController)
{
    auto Component = GetVictoryCrownComponent(PlayerController);
    static auto GetCrownFn = Component ? Component->GetFunction("GetCrownInPlayerInventory") : nullptr;
    if (!Component || !GetCrownFn)
        return false;
    struct
    {
        UObject* ReturnValue = nullptr;
    } Params;
    Component->ProcessEvent(GetCrownFn, &Params);
    return Params.ReturnValue != nullptr;
}

static void SetVictoryCrownFlag(AFortPlayerControllerAthena* PlayerController, const char* Field)
{
    auto Component = GetVictoryCrownComponent(PlayerController);
    if (!Component)
        return;
    auto Offset = Component->GetOffset(Field);
    if (Offset != -1)
        *(bool*)(__int64(Component) + Offset) = true;
}

static bool HasVictoryCrownGuarded(AFortPlayerControllerAthena* PlayerController)
{
    __try
    {
        return HasVictoryCrown(PlayerController);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

bool AFortPlayerControllerAthena::HasVictoryCrownSafe(AFortPlayerControllerAthena* PlayerController)
{
    return VersionInfo.FortniteVersion >= 19 && HasVictoryCrownGuarded(PlayerController);
}

static void GiveVictoryCrown(AFortPlayerControllerAthena* PlayerController)
{
    static auto Crown = FindObject<UFortItemDefinition>(L"/VictoryCrownsGameplay/Items/AGID_VictoryCrown.AGID_VictoryCrown");
    if (!Crown || !PlayerController || !PlayerController->WorldInventory || HasVictoryCrown(PlayerController))
        return;

    TArray<FFortItemEntryStateValue> StateValues{};
    auto Value = (FFortItemEntryStateValue*)malloc(FFortItemEntryStateValue::Size());
    memset((PBYTE)Value, 0, FFortItemEntryStateValue::Size());
    Value->IntValue = 1;
    Value->StateType = 2;
    StateValues.Add(*Value, FFortItemEntryStateValue::Size());
    free(Value);
    PlayerController->WorldInventory->GiveItem(Crown, 1, 0, 0, true, true, 0, StateValues);
    StateValues.Free();
}

void AFortPlayerControllerAthena::GrantOwedVictoryCrown(AFortPlayerControllerAthena* PlayerController)
{
    if (VersionInfo.FortniteVersion < 19 || LategameConfig::bLateGame || !PlayerController || !PlayerController->MyFortPawn)
        return;

    static std::vector<AFortPlayerControllerAthena*> Checked;
    if (std::find(Checked.begin(), Checked.end(), PlayerController) != Checked.end())
        return;
    Checked.push_back(PlayerController);

    auto Name = GUI::GetPlayerName(PlayerController);
    auto& Holders = CrownHolders();
    if (Name.empty() || std::find(Holders.begin(), Holders.end(), Name) == Holders.end())
        return;

    GiveVictoryCrown(PlayerController);
    BORON_LOG("[Boron][Crown] %s starts crowned\n", Name.c_str());
}

static void RecordVictoryCrownResultImpl(AFortPlayerControllerAthena* PlayerController, bool bWon, bool bWasCrowned)
{
    auto Name = GUI::GetPlayerName(PlayerController);
    if (Name.empty())
        return;

    auto& Holders = CrownHolders();
    auto It = std::find(Holders.begin(), Holders.end(), Name);
    if (bWon)
    {
        SetVictoryCrownFlag(PlayerController, "bWonCrownInMatch");
        if (bWasCrowned)
            SetVictoryCrownFlag(PlayerController, "bWonRoyalRoyale");
        if (It == Holders.end())
            Holders.push_back(Name);
        BORON_LOG("[Boron][Crown] %s won%s\n", Name.c_str(), bWasCrowned ? " a Crowned Victory Royale" : "");
    }
    else if (It != Holders.end())
        Holders.erase(It);
    SaveCrownHolders();
}

static bool RecordVictoryCrownResultGuarded(AFortPlayerControllerAthena* PlayerController, bool bWon, bool bWasCrowned)
{
    __try
    {
        RecordVictoryCrownResultImpl(PlayerController, bWon, bWasCrowned);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}

void AFortPlayerControllerAthena::RecordVictoryCrownResult(AFortPlayerControllerAthena* PlayerController, bool bWon, bool bWasCrowned)
{
    if (VersionInfo.FortniteVersion < 19 || LategameConfig::bLateGame || !PlayerController)
        return;
    if (!RecordVictoryCrownResultGuarded(PlayerController, bWon, bWasCrowned))
        BORON_LOG("[Boron][Crown] result for pc=%p faulted, skipped\n", (void*)PlayerController);
}

static void ProbeQuickEdit(AFortPlayerControllerAthena* PlayerController)
{
    static auto QuickEditClass = FindClass("FortControllerComponent_QuickEdit");
    if (!QuickEditClass)
        return;
    auto Component = (UObject*)PlayerController->GetComponentByClass(QuickEditClass);
    if (!Component)
    {
        BORON_LOG("[Boron][SimpleEdit] no QuickEdit component on PC %p\n", PlayerController);
        return;
    }
    auto Base = Memcury::PE::GetModuleBase();
    if (!QuickEditServerSetEnabledOG)
    {
        auto Slot = (void**)Component->Vft + 0x580 / 8;
        QuickEditServerSetEnabledOG = (void (*)(UObject*, bool))*Slot;
        DWORD Old;
        VirtualProtect(Slot, 8, PAGE_EXECUTE_READWRITE, &Old);
        *Slot = (void*)QuickEditServerSetEnabled;
        VirtualProtect(Slot, 8, Old, &Old);
    }
    EnsureQuickEditSettings(Component);
    auto CanEnableTable = *(UObject**)(__int64(Component) + 0x110 + 8);
    auto CanEnableRow = *(FName*)(__int64(Component) + 0x110 + 0x10);
    BORON_LOG("[Boron][SimpleEdit] t=%.1f comp=%p cls=%s bEnabled=%d CanEnable=%.2f table=%s row=%s impl=0x%llx\n",
        (float)UGameplayStatics::GetTimeSeconds(UWorld::GetWorld()), Component, Component->Class->Name.ToString().c_str(), (int)*(uint8*)(__int64(Component) + 0x360),
        *(float*)(__int64(Component) + 0x110), CanEnableTable ? CanEnableTable->Name.ToString().c_str() : "null",
        CanEnableRow.ToString().c_str(), (unsigned long long)(__int64(QuickEditServerSetEnabledOG) - __int64(Base)));
}

static std::unordered_map<void*, bool> g_InvOverrideGiven;

static int LoadoutClip(UFortItemDefinition* Def)
{
    auto Weapon = Def ? Def->Cast<UFortWeaponItemDefinition>() : nullptr;
    auto Stats = Weapon ? AFortInventory::GetStats(Weapon) : nullptr;
    return Stats ? Stats->ClipSize : 0;
}
static void ApplyInventoryOverrideMutators(AFortPlayerControllerAthena* PlayerController);

static void ServerAcknowledgePossession_Impl(AFortPlayerControllerAthena* PlayerController, AActor* Pawn)
{
    if (!Pawn || !PlayerController->WorldInventory)
    {
        if (VersionInfo.EngineVersion >= 5.4)
            BORON_LOG("[Boron][Pawn] ServerAcknowledgePossession_Impl skipped (Pawn=%p WorldInventory=%p)\n", (void*)Pawn, (void*)(PlayerController ? PlayerController->WorldInventory : nullptr));
        return;
    }

    if (Offsets::FortniteCL == 39768313)
        ProbeQuickEdit(PlayerController);

    AFortGameMode::ArenaNotifyMatchEntered(PlayerController);

    auto FortPawn = (AFortPlayerPawnAthena*)Pawn;

    if (VersionInfo.EngineVersion >= 5.4)
    {
        PlayerController->AcknowledgedPawn = Pawn;

       // skins? bruh this bull shit is hard
        if (!PlayerController->MyFortPawn)
            PlayerController->MyFortPawn = FortPawn;
        if (!PlayerController->Pawn)
            PlayerController->Pawn = FortPawn;
    }

    auto Num = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Num();

    if (VersionInfo.EngineVersion >= 5.4)
    {
        static int posn = 0;
        if (posn++ < 8)
        {
            BORON_LOG("[Boron][Loadout] possession #%d Num=%d pawn=%p (loadout re-gives when Num==0)\n", posn, Num, (void*)Pawn);

            if (Offsets::Is3400())
            {
                auto MachineClass = FindClass("GameFeaturePluginStateMachine");
                auto FeatureClass = FindClass("FortGameFeatureData");
                int Active = 0, Machines = 0;
                for (int i = 0; MachineClass && FeatureClass && i < TUObjectArray::Num(); i++)
                {
                    auto Object = TUObjectArray::GetObjectByIndex(i);
                    if (!Object || !Object->Class || Object->IsDefaultObject() || !Object->IsA(MachineClass))
                        continue;
                    auto State = *(uint8*)(__int64(Object) + 0x28);
                    Machines++;
                    Active += State == 36;
                    for (int Off : { 0xD8, 0xD0, 0xE0, 0xC8 })
                    {
                        auto Feature = *(const UObject**)(__int64(Object) + Off);
                        if (!Feature || IsBadReadPtr(Feature, 0x30) || !Feature->Class || !Feature->IsA(FeatureClass))
                            continue;
                        auto Name = Feature->Outer ? Feature->Outer->Name.ToString() : Feature->Name.ToString();
                        for (auto Wanted : { "/MovementModeExtensionHelpers/", "/TacticalSprintGame/", "/ClamberingContent/", "/Sliding/", "/SlideImpulse/", "/LootCurrentSeason/" })
                            if (strstr(Name.c_str(), Wanted))
                                BORON_LOG("[Boron][MoveGFP] state %s = %d (36 = active)\n", Wanted, (int)State);
                        break;
                    }
                }
                BORON_LOG("[Boron][MoveGFP] %d of %d plugins active\n", Active, Machines);

                for (auto Name : { "TacticalSprintControllerComponent_C", "TacticalSprintEnergyComponent_C", "PlayerClamberingComponent_C", "BP_FortControllerComponent_Sliding_C" })
                {
                    auto ComponentClass = FindClass(Name);
                    BORON_LOG("[Boron][MoveGFP] %s class=%d onController=%d onPawn=%d\n", Name, (int)(ComponentClass != nullptr),
                              (int)(ComponentClass && PlayerController->GetComponentByClass((UClass*)ComponentClass) != nullptr),
                              (int)(ComponentClass && FortPawn->GetComponentByClass((UClass*)ComponentClass) != nullptr));
                }
            }

            BORON_LOG("[Boron][MME] pawn=%p registeredLogic=%d activeExt=%p moveComp=%p\n",
                   (void*)FortPawn,
                   FortPawn->HasRegisteredMovementModeExtentionLogic() ? FortPawn->RegisteredMovementModeExtentionLogic.Num() : -1,
                   FortPawn->HasRepActiveMovementModeExtension() ? FortPawn->RepActiveMovementModeExtension : nullptr,
                   FortPawn->HasCharacterMovement() ? (void*)FortPawn->CharacterMovement : nullptr);
        }

        if (FortPawn->HasCharacterMovement())
        {
            if (auto MoveComp = FortPawn->CharacterMovement)
            {
                if (MoveComp->HasbIgnoreClientMovementErrorChecksAndCorrection())
                    MoveComp->bIgnoreClientMovementErrorChecksAndCorrection = true;

                if (MoveComp->HasbServerAcceptClientAuthoritativePosition())
                    MoveComp->bServerAcceptClientAuthoritativePosition = true;
            }
        }

        if (FortPawn->HasMesh())
        {
            if (auto SkelMesh = (USkeletalMeshComponent*)FortPawn->Mesh)
            {
                static int meshn = 0;
                bool bMeshLog = meshn++ < 4;
                int Before = SkelMesh->HasVisibilityBasedAnimTickOption() ? (int)SkelMesh->VisibilityBasedAnimTickOption : -1;

                if (SkelMesh->HasVisibilityBasedAnimTickOption())
                    SkelMesh->VisibilityBasedAnimTickOption = 0;

                if (SkelMesh->HasbEnableUpdateRateOptimizations())
                    SkelMesh->bEnableUpdateRateOptimizations = false;

                if (bMeshLog)
                    BORON_LOG("[Boron][AnimTick] mesh=%p visTick %d -> %d uro=%d\n", (void*)SkelMesh, Before,
                           SkelMesh->HasVisibilityBasedAnimTickOption() ? (int)SkelMesh->VisibilityBasedAnimTickOption : -1,
                           SkelMesh->HasbEnableUpdateRateOptimizations() ? (int)SkelMesh->bEnableUpdateRateOptimizations : -1);
            }
        }

        UClamberingComponent::Configure(Pawn);
    }

    auto GameMode = (AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode;

    auto Playlist = VersionInfo.FortniteVersion >= 3.5 && GameMode->HasWarmupRequiredPlayerCount()
                        ? (GameMode->GameState->HasCurrentPlaylistInfo() ? GameMode->GameState->CurrentPlaylistInfo.BasePlaylist : GameMode->GameState->CurrentPlaylistData)
                        : nullptr;
    if (Playlist && Playlist->RespawnType > 0 && Num > 0)
    {
        if (LategameConfig::bLateGame)
            GiveLateGameShield(FortPawn);
    }
    if ((!GameRuleConfig::bKeepInventory || LategameConfig::bLateGame) && PlayerController->WorldInventory && !(VersionInfo.FortniteVersion == 17.20 && g_InvOverrideGiven[PlayerController]))
    {
        UEAllocatedVector<FGuid> GuidsToRemove;
        for (int i = 0; i < PlayerController->WorldInventory->Inventory.ReplicatedEntries.Num(); i++)
        {
            auto& Entry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Get(i, FFortItemEntry::Size());

            if (Entry.ItemDefinition->CanBeDropped())
            {
                // NewPlayer->WorldInventory->Inventorxy.ReplicatedEntries.Remove(i, FFortItemEntry::Size());
                // i--;

                GuidsToRemove.push_back(Entry.ItemGuid);
            }
            if (VersionInfo.FortniteVersion < 3 && Entry.ItemDefinition->ItemType == EFortItemType::GetWeaponHarvest())
            {
                // PlayerController->ServerExecuteInventoryItem(Entry.ItemGuid);
                // PlayerController->QuickBars->ServerActivateSlotInternal(0, 0, 0.f, true);
            }
        }

        for (auto& Guid : GuidsToRemove)
            PlayerController->WorldInventory->Remove(Guid);
    }

    if (VersionInfo.FortniteVersion == 17.20)
        BORON_LOG("[Boron][Possess] items=%d inAircraft=%d\n", PlayerController->WorldInventory ? PlayerController->WorldInventory->Inventory.ReplicatedEntries.Num() : -1, (int)PlayerController->IsInAircraft());
    if (VersionInfo.FortniteVersion == 17.20 && PlayerController->WorldInventory && !PlayerController->IsInAircraft())
    {
        auto PhaseState = UWorld::GetWorld() ? (UObject*)UWorld::GetWorld()->GameState : nullptr;
        static auto PhaseOff = PhaseState ? PhaseState->GetOffset("GamePhase") : -1;
        if (PhaseState && PhaseOff != -1 && GetFromOffset<uint8>(PhaseState, PhaseOff) >= 3)
            ApplyInventoryOverrideMutators(PlayerController);
    }

    if (VersionInfo.FortniteVersion >= 18)
    {
        if (VersionInfo.FortniteVersion >= 25.20)
        {
            static auto Effect = FindObject<UClass>(L"/Game/Athena/SafeZone/GE_OutsideSafeZoneDamage.GE_OutsideSafeZoneDamage_C");

            bool Found = false;
            auto PawnASC = (VersionInfo.EngineVersion >= 5.4 && PlayerController->MyFortPawn && PlayerController->MyFortPawn->HasAbilitySystemComponent())
                               ? (UAbilitySystemComponent*)PlayerController->MyFortPawn->AbilitySystemComponent
                               : nullptr;
            auto AbilitySystemComponent = PawnASC ? PawnASC : PlayerController->PlayerState->AbilitySystemComponent;

            static bool loggedStormAsc = false;

            if (!loggedStormAsc)
            {
                loggedStormAsc = true;
                BORON_LOG("[Boron][Storm] damage effect ASC pawn=%p ps=%p using=%s\n", (void*)PawnASC,
                       (void*)PlayerController->PlayerState->AbilitySystemComponent, PawnASC ? "pawn" : "playerstate");
            }

            for (int i = 0; i < AbilitySystemComponent->ActiveGameplayEffects.GameplayEffects_Internal.Num(); i++)
            {
                auto& ActiveEffect = AbilitySystemComponent->ActiveGameplayEffects.GameplayEffects_Internal.Get(i, FActiveGameplayEffect::Size());

                if (ActiveEffect.Spec.Def)
                    if (ActiveEffect.Spec.Def->IsA(Effect))
                    {
                        Found = true;
                        break;
                    }
            }

            if (!Found)
            {
                auto EffectHandle = FGameplayEffectContextHandle();
                auto SpecHandle = AbilitySystemComponent->BP_ApplyGameplayEffectToSelf(Effect, 0.f, EffectHandle);

                // AbilitySystemComponent->SetActiveGameplayEffectLevel(SpecHandle, 1);

                AbilitySystemComponent->UpdateActiveGameplayEffectSetByCallerMagnitude(SpecHandle, FGameplayTag(FName(L"SetByCaller.StormCampingDamage")), 1.f);
            }
        }
    }

    auto Interface = PlayerController->PlayerState->GetInterface(IFortAbilitySystemInterface::StaticClass());

    if (VersionInfo.EngineVersion >= 5.4)
    {
        static bool loggedInit = false;

        if (!loggedInit)
        {
            loggedInit = true;
            BORON_LOG("[Boron][Abilities] InitializePlayerGameplayAbilities_=0x%llX Interface=%p GameMode::AbilitySets.Num=%d ASC=%p\n",
                   (unsigned long long)InitializePlayerGameplayAbilities_, (void*)Interface,
                   AFortGameMode::AbilitySets.Num(),
                   (void*)PlayerController->PlayerState->AbilitySystemComponent);
        }
    }

    if (InitializePlayerGameplayAbilities_ && Interface)
    {
        auto InitializePlayerGameplayAbilities = (void (*&)(const IInterface*))InitializePlayerGameplayAbilities_;

        InitializePlayerGameplayAbilities(Interface);

        if (Offsets::Is3400())
        {
            auto ASC = PlayerController->PlayerState->AbilitySystemComponent;
            bool bHasTacticalSprint = false;
            int Granted = ASC ? ASC->ActivatableAbilities.Items.Num() : 0;
            for (int i = 0; i < Granted; i++)
            {
                auto Ability = ASC->ActivatableAbilities.Items.Get(i, FGameplayAbilitySpec::Size()).Ability;
                if (Ability && ((UObject*)Ability)->Name.ToString().find("TacticalSprint") != std::string::npos)
                    bHasTacticalSprint = true;
            }
            BORON_LOG("[Boron][Abilities] native init granted=%d tacticalSprint=%d\n", Granted, (int)bHasTacticalSprint);

            if (ASC && !bHasTacticalSprint)
                for (auto Path : { L"/TacticalSprintGame/Gameplay/AS_TacticalSprint.AS_TacticalSprint", L"/SlideImpulse/Gameplay/AS_SlideImpulse.AS_SlideImpulse" })
                    if (auto Set = FindObject<UFortAbilitySet>(Path))
                    {
                        Set->AddToRoot();
                        ASC->GiveAbilitySet(Set);
                        BORON_LOG("[Boron][Abilities] native init missed it, granted %ls\n", Path);
                    }
        }
    }
    else
    {
        if (VersionInfo.FortniteVersion >= 33 && AFortGameMode::AbilitySets.Num() == 0)
        {
            static const wchar_t* FallbackSets[] = {
                L"/Game/Abilities/Player/Generic/Traits/DefaultPlayer/GAS_AthenaPlayer.GAS_AthenaPlayer",
                L"/TacticalSprintGame/Gameplay/AS_TacticalSprint.AS_TacticalSprint",
                L"/Ascender/Gameplay/Ascender/AS_Ascender.AS_Ascender",
                L"/HillScramble/Gameplay/AS_HillScramble.AS_HillScramble",
                L"/SlideImpulse/Gameplay/AS_SlideImpulse.AS_SlideImpulse",
            };

            for (auto Path : FallbackSets)
                if (auto Set = FindObject<UFortAbilitySet>(Path))
                {
                    Set->AddToRoot();
                    AFortGameMode::AbilitySets.Add(Set);
                    BORON_LOG("[Boron][Abilities] fallback set %ls\n", Path);
                }
        }

        for (auto& AbilitySet : AFortGameMode::AbilitySets)
            PlayerController->PlayerState->AbilitySystemComponent->GiveAbilitySet(AbilitySet);
    }

   //hurdle  stuff i tryed
    if (VersionInfo.EngineVersion >= 5.4 && PlayerController->PlayerState->AbilitySystemComponent)
    {
        // NOTE: Utils::GetAll() is GetAllActorsOfClass -> ACTORS only. UFortAbilitySet is a data
        // asset (UObject), so it always returns 0. Walk the object array directly instead.
        static std::vector<const UFortAbilitySet*> MovementSets;
        static const UFortAbilitySet* DoorBashSet = nullptr;
        static bool abilScanned = false;

        if (!abilScanned)
        {
            abilScanned = true;

            auto AbilitySetClass = FindClass("FortAbilitySet");
            int total = 0;

            if (AbilitySetClass)
                for (int i = 0; i < TUObjectArray::Num(); i++)
                {
                    auto Obj = TUObjectArray::GetObjectByIndex(i);

                    if (!Obj || Obj->IsDefaultObject() || !Obj->IsA(AbilitySetClass))
                        continue;

                    total++;
                    auto nm = Obj->Name.ToString();

                    BORON_LOG("[Boron][Abilities] set[%d] %s\n", total, nm.c_str());

                    if (VersionInfo.FortniteVersion >= 32 && strcmp(nm.c_str(), "AS_DoorBash") == 0)
                    {
                        Obj->AddToRoot();
                        DoorBashSet = (const UFortAbilitySet*)Obj;
                    }

                    if (strstr(nm.c_str(), "Clamber") || strstr(nm.c_str(), "Hurdle") || strstr(nm.c_str(), "Mantle")
                        || strstr(nm.c_str(), "Traversal") || strstr(nm.c_str(), "Vault"))
                    {
                        Obj->AddToRoot();
                        MovementSets.push_back((const UFortAbilitySet*)Obj);
                        BORON_LOG("[Boron][Abilities] found movement set: %s\n", nm.c_str());
                    }
                }

            BORON_LOG("[Boron][Abilities] class=%p FortAbilitySet objects=%d movement sets found=%d\n",
                   (void*)AbilitySetClass, total, (int)MovementSets.size());
        }

        if (!DoorBashSet && VersionInfo.FortniteVersion >= 32)
        {
            static int dbTries = 0;
            if (dbTries++ < 3)
            {
                DoorBashSet = (const UFortAbilitySet*)FindObject<UFortAbilitySet>(L"/DoorBashContent/Gameplay/AS_DoorBash.AS_DoorBash");
                if (DoorBashSet)
                    ((UObject*)DoorBashSet)->AddToRoot();
                BORON_LOG("[Boron][Abilities] AS_DoorBash load by path -> %p\n", (void*)DoorBashSet);
            }
        }

        static std::vector<void*> GrantedTo;
        auto ASC = (void*)PlayerController->PlayerState->AbilitySystemComponent;
        bool bAlreadyGranted = false;

        for (auto Existing : GrantedTo)
            if (Existing == ASC)
            {
                bAlreadyGranted = true;
                break;
            }

        if (!bAlreadyGranted)
        {
            GrantedTo.push_back(ASC);
            ApplyGFPPlayerAttributesCH6(PlayerController);

            if (DoorBashSet)
            {
                PlayerController->PlayerState->AbilitySystemComponent->GiveAbilitySet(DoorBashSet);
                BORON_LOG("[Boron][Abilities] granted AS_DoorBash to asc=%p\n", ASC);
            }

#if 0
            for (auto Set : MovementSets)
                if (Set)
                    PlayerController->PlayerState->AbilitySystemComponent->GiveAbilitySet(Set);
#endif

            BORON_LOG("[Boron][Abilities] granted %d movement sets to asc=%p (grant disabled, cd85901 parity)\n", (int)MovementSets.size(), ASC);
        }

#if 0
        static bool bReappliedMME = false;

        if (!bReappliedMME)
        {
            bReappliedMME = true;

            UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"Fort.MME.Hurdle 1"), nullptr);
            UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"Fort.MME.Clambering 1"), nullptr);
        }
#endif
    }

    if (Num == 0)
    {
        static auto SmartItemDefClass = FindClass("FortSmartBuildingItemDefinition");
        static bool HasCosmeticLoadoutPC = PlayerController->HasCosmeticLoadoutPC();
        static bool HasCustomizationLoadout = PlayerController->HasCustomizationLoadout();

        static auto FallbackHarvest = FindObject<UFortItemDefinition>(L"/Game/Athena/Items/Weapons/WID_Harvest_Pickaxe_Athena_C_T01.WID_Harvest_Pickaxe_Athena_C_T01");

        static auto LoadoutCosmeticCls = FindClass("FortControllerComponent_CosmeticLoadout");
        auto LoadoutCtrlComp = LoadoutCosmeticCls
                                   ? (UFortControllerComponent_CosmeticLoadout*)PlayerController->GetComponentByClass((UClass*)LoadoutCosmeticCls)
                                   : nullptr;

        const UFortItemDefinition* CachedPickaxeWeapon = nullptr;

        if (LoadoutCtrlComp && LoadoutCtrlComp->HasCachedAthenaLoadout() && LoadoutCtrlComp->CachedAthenaLoadout.Pickaxe)
        {
            auto CachedDef = LoadoutCtrlComp->CachedAthenaLoadout.Pickaxe->WeaponDefinition;

            if (CachedDef && !strstr(CachedDef->Name.ToString().c_str(), "Bean"))
                CachedPickaxeWeapon = CachedDef;
        }

        auto SafePickaxeDef = [&](const UFortItemDefinition* Def) -> const UFortItemDefinition*
        {
            bool bad = !Def;

            if (Def)
                bad = strstr(Def->Name.ToString().c_str(), "Bean") != nullptr;

            if (!bad)
                return Def;

            auto Replacement = CachedPickaxeWeapon ? CachedPickaxeWeapon : FallbackHarvest;

            BORON_LOG("[Boron][Loadout] pickaxe %s -> %s\n", Def ? Def->Name.ToString().c_str() : "null",
                   Replacement ? Replacement->Name.ToString().c_str() : "null");

            return Replacement;
        };

        bool bGavePickaxe = false;

        if (HasCosmeticLoadoutPC && PlayerController->CosmeticLoadoutPC.Pickaxe)
        {
            PlayerController->WorldInventory->GiveItem(SafePickaxeDef(PlayerController->CosmeticLoadoutPC.Pickaxe->WeaponDefinition));
            bGavePickaxe = true;
        }
        else if (HasCustomizationLoadout && PlayerController->CustomizationLoadout.Pickaxe)
        {
            PlayerController->WorldInventory->GiveItem(SafePickaxeDef(PlayerController->CustomizationLoadout.Pickaxe->WeaponDefinition));
            bGavePickaxe = true;
        }
        else if (HasCosmeticLoadoutPC || HasCustomizationLoadout) // fix ur backend gng
        {
            static auto DefaultPickaxe = FindObject<UFortItemDefinition>(L"/Game/Athena/Items/Weapons/WID_Harvest_Pickaxe_Athena_C_T01.WID_Harvest_Pickaxe_Athena_C_T01");

            PlayerController->WorldInventory->GiveItem(DefaultPickaxe);
            bGavePickaxe = true;
        }

       // bs
        if (GameMode->StartingItems.Num() == 0 || VersionInfo.EngineVersion >= 5.4)
        {
            static bool gaveOnce = false;
            if (VersionInfo.EngineVersion >= 5.4 && !gaveOnce) { gaveOnce = true; BORON_LOG("[Boron][Loadout] CH5 giving default pickaxe + builds + edit tool\n"); }
            static auto DefaultPickaxe = FindObject<UFortItemDefinition>(L"/Game/Athena/Items/Weapons/WID_Harvest_Pickaxe_Athena_C_T01.WID_Harvest_Pickaxe_Athena_C_T01");
            static auto WallBuild = FindObject<UFortItemDefinition>(L"/Game/Items/Weapons/BuildingTools/BuildingItemData_Wall.BuildingItemData_Wall");
            static auto FloorBuild = FindObject<UFortItemDefinition>(L"/Game/Items/Weapons/BuildingTools/BuildingItemData_Floor.BuildingItemData_Floor");
            static auto StairBuild = FindObject<UFortItemDefinition>(L"/Game/Items/Weapons/BuildingTools/BuildingItemData_Stair_W.BuildingItemData_Stair_W");
            static auto ConeBuild = FindObject<UFortItemDefinition>(L"/Game/Items/Weapons/BuildingTools/BuildingItemData_RoofS.BuildingItemData_RoofS");
            static auto EditTool = FindObject<UFortItemDefinition>(L"/Game/Items/Weapons/BuildingTools/EditTool.EditTool");

            if (VersionInfo.EngineVersion >= 5.4)
            {
                static bool loggedDefs = false;

                if (!loggedDefs)
                {
                    loggedDefs = true;
                    BORON_LOG("[Boron][Loadout] CH5 defs: pickaxe=%p wall=%p floor=%p stair=%p cone=%p edit=%p\n",
                           (void*)DefaultPickaxe, (void*)WallBuild, (void*)FloorBuild,
                           (void*)StairBuild, (void*)ConeBuild, (void*)EditTool);
                }
            }

            if (!bGavePickaxe)
                PlayerController->WorldInventory->GiveItem(DefaultPickaxe);

            PlayerController->WorldInventory->GiveItem(WallBuild);
            PlayerController->WorldInventory->GiveItem(FloorBuild);
            PlayerController->WorldInventory->GiveItem(StairBuild);
            PlayerController->WorldInventory->GiveItem(ConeBuild);
            PlayerController->WorldInventory->GiveItem(EditTool);

            if (VersionInfo.EngineVersion >= 5.4)
            {
                static auto WoodMat = FindObject<UFortItemDefinition>(L"/Game/Items/ResourcePickups/WoodItemData.WoodItemData");
                static auto StoneMat = FindObject<UFortItemDefinition>(L"/Game/Items/ResourcePickups/StoneItemData.StoneItemData");
                static auto MetalMat = FindObject<UFortItemDefinition>(L"/Game/Items/ResourcePickups/MetalItemData.MetalItemData");

                BORON_LOG("[Boron][Loadout] CH5 mats: wood=%p stone=%p metal=%p bBuildFree=%d\n",
                       (void*)WoodMat, (void*)StoneMat, (void*)MetalMat, (int)GameRuleConfig::bInfiniteMats);

                if (WoodMat)
                    PlayerController->WorldInventory->GiveItem(WoodMat, 500);
                if (StoneMat)
                    PlayerController->WorldInventory->GiveItem(StoneMat, 500);
                if (MetalMat)
                    PlayerController->WorldInventory->GiveItem(MetalMat, 500);

                if (GameRuleConfig::bInfiniteMats && PlayerController->HasbBuildFree())
                    PlayerController->bBuildFree = true;
            }
        }
        else
            for (int i = 0; i < GameMode->StartingItems.Num(); i++)
            {
                auto& StartingItem = GameMode->StartingItems.Get(i, FItemAndCount::Size());

                if (StartingItem.Count && (!SmartItemDefClass || !StartingItem.Item->IsA(SmartItemDefClass)))
                    PlayerController->WorldInventory->GiveItem(StartingItem.Item, StartingItem.Count);
            }

        /*auto pickaxeEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([](FFortItemEntry& entry)
            { return entry.ItemDefinition->IsA<UFortWeaponMeleeItemDefinition>(); }, FFortItemEntry::Size());

        if (pickaxeEntry && VersionInfo.FortniteVersion > 3)
        {
            PlayerController->ServerExecuteInventoryItem(pickaxeEntry->ItemGuid);
            PlayerController->ClientEquipItem(pickaxeEntry->ItemGuid, true);
        }*/

        if (VersionInfo.EngineVersion < 5.4)
        {
            UFortKismetLibrary::UpdatePlayerCustomCharacterPartsVisualization(PlayerController->PlayerState);
            if (!UFortKismetLibrary::UpdatePlayerCustomCharacterPartsVisualization__Ptr && ApplyCharacterCustomization)
                ((void (*)(AActor*, AActor*))ApplyCharacterCustomization)(PlayerController->PlayerState, Pawn);
        }

        auto Interface = PlayerController->PlayerState->GetInterface(IFortAbilitySystemInterface::StaticClass());
        if (InitializePlayerGameplayAbilities_ && Interface)
        {
            auto InitializePlayerGameplayAbilities = (void (*&)(const IInterface*))InitializePlayerGameplayAbilities_;

            InitializePlayerGameplayAbilities(Interface);
        }
        else
            for (auto& AbilitySet : AFortGameMode::AbilitySets)
                PlayerController->PlayerState->AbilitySystemComponent->GiveAbilitySet(AbilitySet);
    }
    else if (LategameConfig::bLateGame && (!GameRuleConfig::bKeepInventory || LategameConfig::bLateGame))
    {
        auto Shotgun = LateGame::GetShotgun();
        auto AssaultRifle = LateGame::GetAssaultRifle();
        auto Sniper = LateGame::GetUtility();
        auto Heal = LateGame::GetHeal(0);
        auto HealSlot2 = LateGame::GetHeal(1);

        int ShotgunClipSize = 0;
        int AssaultRifleClipSize = 0;
        int SniperClipSize = 0;
        int HealClipSize = 0;
        int HealSlot2ClipSize = 0;

        if (auto Weapon = !Shotgun.Item ? nullptr : (Shotgun.Item->IsA<UFortGadgetItemDefinition>() ? ((UFortGadgetItemDefinition*)Shotgun.Item)->GetWeaponItemDefinition() : Shotgun.Item->Cast<UFortWeaponItemDefinition>()))
            ShotgunClipSize = AFortInventory::GetStats(Weapon)->ClipSize;
        if (auto Weapon = !AssaultRifle.Item ? nullptr : (AssaultRifle.Item->IsA<UFortGadgetItemDefinition>() ? ((UFortGadgetItemDefinition*)AssaultRifle.Item)->GetWeaponItemDefinition() : AssaultRifle.Item->Cast<UFortWeaponItemDefinition>()))
            AssaultRifleClipSize = AFortInventory::GetStats(Weapon)->ClipSize;
        if (auto Weapon = !Sniper.Item ? nullptr : (Sniper.Item->IsA<UFortGadgetItemDefinition>() ? ((UFortGadgetItemDefinition*)Sniper.Item)->GetWeaponItemDefinition() : Sniper.Item->Cast<UFortWeaponItemDefinition>()))
            SniperClipSize = AFortInventory::GetStats(Weapon)->ClipSize;
        if (auto Weapon = !Heal.Item ? nullptr : (Heal.Item->IsA<UFortGadgetItemDefinition>() ? ((UFortGadgetItemDefinition*)Heal.Item)->GetWeaponItemDefinition() : Heal.Item->Cast<UFortWeaponItemDefinition>()))
            HealClipSize = AFortInventory::GetStats(Weapon)->ClipSize;
        if (auto Weapon = !HealSlot2.Item ? nullptr : (HealSlot2.Item->IsA<UFortGadgetItemDefinition>() ? ((UFortGadgetItemDefinition*)HealSlot2.Item)->GetWeaponItemDefinition() : HealSlot2.Item->Cast<UFortWeaponItemDefinition>()))
            HealSlot2ClipSize = AFortInventory::GetStats(Weapon)->ClipSize;

        PlayerController->WorldInventory->GiveItem(LateGame::GetResource(EFortResourceType::Wood), 500);
        PlayerController->WorldInventory->GiveItem(LateGame::GetResource(EFortResourceType::Stone), 500);
        PlayerController->WorldInventory->GiveItem(LateGame::GetResource(EFortResourceType::Metal), 500);

        PlayerController->WorldInventory->GiveItem(LateGame::GetAmmo(EAmmoType::Assault), 250);
        PlayerController->WorldInventory->GiveItem(LateGame::GetAmmo(EAmmoType::Shotgun), 50);
        PlayerController->WorldInventory->GiveItem(LateGame::GetAmmo(EAmmoType::Submachine), 400);
        PlayerController->WorldInventory->GiveItem(LateGame::GetAmmo(EAmmoType::Rocket), 6);
        PlayerController->WorldInventory->GiveItem(LateGame::GetAmmo(EAmmoType::Sniper), 20);

        if (Shotgun.Item)
            PlayerController->WorldInventory->GiveItem(Shotgun.Item, Shotgun.Count, ShotgunClipSize);
        if (AssaultRifle.Item)
            PlayerController->WorldInventory->GiveItem(AssaultRifle.Item, AssaultRifle.Count, AssaultRifleClipSize);
        if (Sniper.Item)
            PlayerController->WorldInventory->GiveItem(Sniper.Item, Sniper.Count, SniperClipSize);
        if (Heal.Item)
            PlayerController->WorldInventory->GiveItem(Heal.Item, Heal.Count, HealClipSize);
        if (HealSlot2.Item)
            PlayerController->WorldInventory->GiveItem(HealSlot2.Item, HealSlot2.Count, HealSlot2ClipSize);
    }

    if (VersionInfo.EngineVersion >= 5.4 && Pawn)
    {
        static auto CtrlCosmeticCls = FindClass("FortControllerComponent_CosmeticLoadout");
        static auto PawnCosmeticCls = FindClass("FortCosmeticLoadoutComponent");

        auto CtrlComp = CtrlCosmeticCls ? (UFortControllerComponent_CosmeticLoadout*)PlayerController->GetComponentByClass((UClass*)CtrlCosmeticCls) : nullptr;
        auto PawnComp = PawnCosmeticCls ? Pawn->GetComponentByClass((UClass*)PawnCosmeticCls) : nullptr;

        int slots = (CtrlComp && CtrlComp->HasCosmeticLoadout()) ? CtrlComp->CosmeticLoadout.Slots.Num() : -1;
        bool pushed = false;

        static auto FallbackPickaxe = (UAthenaPickaxeItemDefinition*)FindObject<UObject>(L"/Game/Athena/Items/Cosmetics/Pickaxes/DefaultPickaxe.DefaultPickaxe");

        auto IsBadPickaxe = [](UAthenaPickaxeItemDefinition* P) -> bool
        {
            if (!P)
                return true;

            auto nm = P->Name.ToString();

            return strstr(nm.c_str(), "Bean") != nullptr;
        };

        UAthenaPickaxeItemDefinition* GoodPickaxe = nullptr;

        if (CtrlComp && CtrlComp->HasCachedAthenaLoadout() && !IsBadPickaxe(CtrlComp->CachedAthenaLoadout.Pickaxe))
            GoodPickaxe = CtrlComp->CachedAthenaLoadout.Pickaxe;

        if (!GoodPickaxe && PlayerController->HasCosmeticLoadoutPC() && !IsBadPickaxe(PlayerController->CosmeticLoadoutPC.Pickaxe))
            GoodPickaxe = PlayerController->CosmeticLoadoutPC.Pickaxe;

        static int pxn = 0;

        if (pxn++ < 4)
            BORON_LOG("[Boron][Cosmetics] pickaxe cached=%s pc=%s chosen=%s\n",
                   (CtrlComp && CtrlComp->HasCachedAthenaLoadout() && CtrlComp->CachedAthenaLoadout.Pickaxe)
                       ? CtrlComp->CachedAthenaLoadout.Pickaxe->Name.ToString().c_str() : "null",
                   (PlayerController->HasCosmeticLoadoutPC() && PlayerController->CosmeticLoadoutPC.Pickaxe)
                       ? PlayerController->CosmeticLoadoutPC.Pickaxe->Name.ToString().c_str() : "null",
                   GoodPickaxe ? GoodPickaxe->Name.ToString().c_str() : "fallback");

        auto FixPickaxe = [&](FFortAthenaLoadout& L, const char* who)
        {
            if (!IsBadPickaxe(L.Pickaxe))
                return;

            auto Replacement = GoodPickaxe ? GoodPickaxe : FallbackPickaxe;

            if (!Replacement)
                return;

            BORON_LOG("[Boron][Cosmetics] %s pickaxe %s -> %s\n", who, L.Pickaxe ? L.Pickaxe->Name.ToString().c_str() : "null",
                   Replacement->Name.ToString().c_str());

            L.Pickaxe = Replacement;
        };

        if (CtrlComp && CtrlComp->HasCachedAthenaLoadout())
            FixPickaxe(CtrlComp->CachedAthenaLoadout, "cached");

        if (PlayerController->HasCosmeticLoadoutPC())
            FixPickaxe(PlayerController->CosmeticLoadoutPC, "pc");

        if (CtrlComp && PawnComp && slots > 0)
        {
            auto SetFn = PawnComp->GetFunction("SetCosmeticLoadout");

            if (SetFn)
            {
                PawnComp->ProcessEvent(SetFn, &CtrlComp->CosmeticLoadout);
                ((UFortCosmeticLoadoutComponent*)PawnComp)->OnRep_CosmeticLoadout();
                pushed = true;
            }
        }

        auto CID = PlayerController->HasCosmeticLoadoutPC() ? PlayerController->CosmeticLoadoutPC.Character : nullptr;
        if (!CID && CtrlComp && CtrlComp->HasCachedAthenaLoadout())
            CID = CtrlComp->CachedAthenaLoadout.Character;

        if (CID && CID->HasHeroDefinition() && CID->HeroDefinition && PlayerController->PlayerState && !(CtrlComp && CtrlComp->HasCosmeticLoadout() && CtrlComp->CosmeticLoadout.Slots.Num() > 0))
        {
            auto PS = (AFortPlayerStateAthena*)PlayerController->PlayerState;

            if (PS->HasHeroType())
            {
                PS->HeroType = (const UObject*)CID->HeroDefinition;

                static int hn = 0;

                if (Utils::LogBudget(hn, 8, "[Cosmetics] herotype"))
                    BORON_LOG("[Boron][Cosmetics] HeroType <- %s (from %s)\n", CID->HeroDefinition->Name.ToString().c_str(), CID->Name.ToString().c_str());
            }
        }

        int partsWritten = 0;
        bool bSlotLoadout = CtrlComp && CtrlComp->HasCosmeticLoadout() && CtrlComp->CosmeticLoadout.Slots.Num() > 0;

        static bool loggedPartsMode = false;

        if (!loggedPartsMode)
        {
            loggedPartsMode = true;
            BORON_LOG("[Boron][Cosmetics] parts mode: slots=%d legacyCID=%s -> %s\n",
                   bSlotLoadout ? CtrlComp->CosmeticLoadout.Slots.Num() : -1,
                   CID ? CID->Name.ToString().c_str() : "null",
                   bSlotLoadout ? "native (slot loadout)" : "legacy ServerChoosePart");
        }

        if (CID && PlayerController->MyFortPawn && !bSlotLoadout)
        {
            auto FortPawn = PlayerController->MyFortPawn;
            static auto ChoosePartFn = FortPawn->GetFunction("ServerChoosePart");

            struct
            {
                uint8_t Part;
                uint8_t pad[7];
                const UObject* ChosenCharacterPart;
            } cp{};

            auto Choose = [&](const UCustomCharacterPart* Part)
            {
                if (!Part || !ChoosePartFn || !Part->HasCharacterPartType() || Part->CharacterPartType >= 7)
                    return;

                cp.Part = Part->CharacterPartType;
                cp.ChosenCharacterPart = Part;
                FortPawn->ProcessEvent(ChoosePartFn, &cp);
                partsWritten++;
            };

            int softResolved = 0;

            static int spn = 0;

            if (CID->HasBaseCharacterParts())
                for (int i = 0; i < CID->BaseCharacterParts.Num(); i++)
                {
                    auto& PartSoft = CID->BaseCharacterParts.Get(i, FSoftObjectPtr::Size());
                    auto Part = PartSoft.Get();

                    if (Part)
                        softResolved++;
                    else if (spn++ < 12)
                    {
                        if (VersionInfo.FortniteVersion >= 23)
                        {
                            auto& PackageName = *(FName*)(__int64(&PartSoft) + (VersionInfo.EngineVersion < 5.3 ? 0x10 : 0x8));

                            if (PackageName.IsValid())
                            {
                                auto Path = PackageName.ToWString();
                                BORON_LOG("[Boron][Cosmetics] softpart[%d] UNRESOLVED: %ls\n", i, Path.c_str());
                            }
                            else
                                BORON_LOG("[Boron][Cosmetics] softpart[%d] UNRESOLVED (empty path)\n", i);
                        }
                        else
                            BORON_LOG("[Boron][Cosmetics] softpart[%d] UNRESOLVED\n", i);
                    }

                    Choose(Part);
                }

            static int sn = 0;
            if (sn++ < 8)
            {
                auto PS = (AFortPlayerStateAthena*)PlayerController->PlayerState;
                std::string PlayerName = "?";

                if (PS && PS->HasPlayerNamePrivate() && PS->PlayerNamePrivate.Num() > 0)
                {
                    auto Wide = PS->PlayerNamePrivate.ToWString();
                    PlayerName = std::string(Wide.begin(), Wide.end());
                }

                BORON_LOG("[Boron][Cosmetics] IDENTITY player='%s' pc=%p ps=%p CID=%s baseParts=%d resolved=%d\n",
                       PlayerName.c_str(), (void*)PlayerController, (void*)PS, CID->Name.ToString().c_str(),
                       CID->HasBaseCharacterParts() ? CID->BaseCharacterParts.Num() : -1, softResolved);
            }

            if (PlayerController->HasCosmeticLoadoutPC() && PlayerController->CosmeticLoadoutPC.Backpack)
                for (auto& Part : PlayerController->CosmeticLoadoutPC.Backpack->CharacterParts)
                    Choose(Part);
        }

        static int pn = 0;
        if (pn++ < 10)
            BORON_LOG("[Boron][Cosmetics] parts: CID=%s hero=%p written=%d\n",
                   CID ? CID->Name.ToString().c_str() : "null",
                   (void*)(CID && CID->HasHeroDefinition() ? CID->HeroDefinition : nullptr), partsWritten);

        static int cn = 0;
        if (cn++ < 10)
            BORON_LOG("[Boron][Cosmetics] possession apply #%d ctrlComp=%p pawnComp=%p slots=%d archetypes=%d pushed=%d\n",
                   cn, (void*)CtrlComp, (void*)PawnComp, slots,
                   (CtrlComp && CtrlComp->HasActiveArchetypes()) ? CtrlComp->ActiveArchetypes.Num() : -1, (int)pushed);

        UFortKismetLibrary::UpdatePlayerCustomCharacterPartsVisualization(PlayerController->PlayerState);

        static int an = 0;
        if (an++ < 10)
            BORON_LOG("[Boron][Cosmetics] applyNative fn=%p ps=%p pawn=%p\n",
                   (void*)ApplyCharacterCustomization, (void*)PlayerController->PlayerState, (void*)Pawn);

        if (ApplyCharacterCustomization && PlayerController->PlayerState && Pawn)
        {
            if (!GuardedApplyCosmetics((void*)ApplyCharacterCustomization, PlayerController->PlayerState, Pawn))
                BORON_LOG("[Boron][Cosmetics] ApplyCharacterCustomization faulted exc=%08X ps=%p pawn=%p - skipped (match teardown?)\n",
                       gLastExecCode, (void*)PlayerController->PlayerState, (void*)Pawn);
        }
    }
}

void AFortPlayerControllerAthena::ServerAcknowledgePossession(UObject* Context, FFrame& Stack)
{
    AActor* Pawn;
    Stack.StepCompiledIn(&Pawn);
    Stack.IncrementCode();
    auto PlayerController = (AFortPlayerControllerAthena*)Context;

    if (!Pawn)
        return;

    static auto Idx = Stack.GetCurrentNativeFunction()->GetVTableIndex();
    auto OGPossession = (void (*)(AFortPlayerControllerAthena*, AActor*))DefaultObjImpl("FortPlayerController")->Vft[Idx];
    OGPossession(PlayerController, Pawn);

    ServerAcknowledgePossession_Impl(PlayerController, Pawn);
}

void AFortPlayerControllerAthena::ServerAcknowledgePossession_Native(AFortPlayerControllerAthena* PlayerController, AActor* Pawn)
{
    static bool once = false;
    if (!once) { once = true; BORON_LOG("[Boron][ExecProbe] ServerAcknowledgePossession_Native FIRED (address hook, Pawn=%p)\n", (void*)Pawn); }

    if (ServerAcknowledgePossession_NativeOG)
        ServerAcknowledgePossession_NativeOG(PlayerController, Pawn);

    if (!Pawn)
        return;

    ServerAcknowledgePossession_Impl(PlayerController, Pawn);
}

uint32 ServerAttemptAircraftJumpVft;

struct FRawLoadoutArray { uint8* Data; int32 Num; int32 Max; };

static const UStruct* LoadoutStruct(const char* Name)
{
    return (const UStruct*)TUObjectArray::FindObject(Name, 0x10, nullptr);
}

static int GiveLoadoutContainer(AFortPlayerControllerAthena* PlayerController, uint8* Container)
{
    static auto ContainerStruct = LoadoutStruct("ItemLoadoutContainer");
    static auto ItemAndCountStruct = LoadoutStruct("ItemAndCount");
    static auto HotfixStruct = LoadoutStruct("HotfixableInventoryOverrideItem");
    if (!ContainerStruct || !Container)
        return 0;
    static auto LoadoutOff = ContainerStruct->GetOffset("Loadout");
    static auto LoadoutListOff = ContainerStruct->GetOffset("LoadoutList");
    int Given = 0;
    if (LoadoutOff != (uint32)-1 && ItemAndCountStruct)
    {
        static auto CountOff = ItemAndCountStruct->GetOffset("Count");
        static auto ItemOff = ItemAndCountStruct->GetOffset("Item");
        static int Size = ItemAndCountStruct->GetPropertiesSize();
        auto& Items = *(FRawLoadoutArray*)(Container + LoadoutOff);
        for (int i = 0; i < Items.Num && Items.Data && Size > 0; i++)
        {
            auto Entry = Items.Data + i * Size;
            auto Def = *(UFortItemDefinition**)(Entry + ItemOff);
            int Count = *(int32*)(Entry + CountOff);
            if (Def && Count > 0)
            {
                PlayerController->WorldInventory->GiveItem(Def, Count, LoadoutClip(Def));
                Given++;
            }
        }
    }
    if (LoadoutListOff != (uint32)-1 && HotfixStruct)
    {
        static auto CountOff = HotfixStruct->GetOffset("Count");
        static auto ItemOff = HotfixStruct->GetOffset("Item");
        static int Size = HotfixStruct->GetPropertiesSize();
        auto& Items = *(FRawLoadoutArray*)(Container + LoadoutListOff);
        for (int i = 0; i < Items.Num && Items.Data && Size > 0; i++)
        {
            auto Entry = Items.Data + i * Size;
            auto Def = *(UFortItemDefinition**)(Entry + ItemOff);
            int Count = (int)((FScalableFloat*)(Entry + CountOff))->Evaluate();
            if (Def && Count > 0)
            {
                PlayerController->WorldInventory->GiveItem(Def, Count, LoadoutClip(Def));
                Given++;
            }
        }
    }
    return Given;
}

static void ApplyInventoryOverrideMutators(AFortPlayerControllerAthena* PlayerController)
{
    static auto MutatorClass = FindClass("FortAthenaMutator_InventoryOverride");
    static auto ContainerStruct = LoadoutStruct("ItemLoadoutContainer");
    static auto BucketStruct = LoadoutStruct("TeamBucketDefinition");
    static auto BucketLoadoutStruct = LoadoutStruct("TeamBucketLoadout");
    if (!MutatorClass || !ContainerStruct || !PlayerController || !PlayerController->WorldInventory)
        return;
    if (g_InvOverrideGiven[PlayerController])
        return;
    g_InvOverrideGiven[PlayerController] = true;

    TArray<AActor*> PhaseMutators;
    Utils::GetAll<AActor>(AFortAthenaMutator_GiveItemsAtGamePhaseStep::StaticClass(), PhaseMutators);
    for (int i = 0; i < PhaseMutators.Num(); i++)
    {
        auto PhaseMutator = (AFortAthenaMutator_GiveItemsAtGamePhaseStep*)PhaseMutators[i];
        if (!PhaseMutator)
            continue;
        for (auto& Item : PhaseMutator->ItemsToGive)
        {
            auto Existing = PlayerController->WorldInventory->Inventory.ItemInstances.Search([&](UFortWorldItem* Entry) { return Entry->ItemEntry.ItemDefinition == Item.ItemToDrop; });
            if (!Existing && Item.ItemToDrop)
                PlayerController->WorldInventory->GiveItem(Item.ItemToDrop, (int)Item.NumberToGive.Evaluate());
        }
    }
    PhaseMutators.Free();

    auto PlayerState = (AFortPlayerStateAthena*)PlayerController->PlayerState;
    uint8 TeamIndex = PlayerState ? PlayerState->TeamIndex : 0;
    static std::unordered_map<uint16, int> TeamPicks;
    static std::unordered_map<uint16, int> TeamMembers;
    static int ContainerSize = ContainerStruct->GetPropertiesSize();

    TArray<AActor*> Mutators;
    Utils::GetAll<AActor>(MutatorClass, Mutators);
    for (int i = 0; i < Mutators.Num(); i++)
    {
        auto Mutator = Mutators[i];
        if (!Mutator)
            continue;
        uint16 PickKey = (uint16)((i << 8) | TeamIndex);
        int GivenCount = 0;

        auto BucketsOff = Mutator->GetOffset("TeamBuckets");
        if (BucketsOff != -1 && BucketStruct && BucketLoadoutStruct)
        {
            static auto BucketEnabledOff = BucketStruct->GetOffset("bEnabled");
            static auto BucketLoadoutsOff = BucketStruct->GetOffset("Loadouts");
            static int BucketSize = BucketStruct->GetPropertiesSize();
            static auto ItemLoadoutOff = BucketLoadoutStruct->GetOffset("ItemLoadout");
            static int BucketLoadoutSize = BucketLoadoutStruct->GetPropertiesSize();
            auto& Buckets = GetFromOffset<FRawLoadoutArray>(Mutator, BucketsOff);
            if (Buckets.Num <= 0 || !Buckets.Data || BucketLoadoutsOff == (uint32)-1 || ItemLoadoutOff == (uint32)-1)
                continue;

            auto Found = TeamPicks.find(PickKey);
            int BucketIndex = -1;
            if (Found != TeamPicks.end())
                BucketIndex = Found->second;
            else
            {
                std::vector<int> Enabled;
                for (int b = 0; b < Buckets.Num; b++)
                    if (BucketEnabledOff == (uint32)-1 || ((FScalableFloat*)(Buckets.Data + b * BucketSize + BucketEnabledOff))->Evaluate() > 0.f)
                        Enabled.push_back(b);
                if (Enabled.empty())
                    continue;
                BucketIndex = Enabled[rand() % Enabled.size()];
                TeamPicks[PickKey] = BucketIndex;
            }

            auto& Loadouts = *(FRawLoadoutArray*)(Buckets.Data + BucketIndex * BucketSize + BucketLoadoutsOff);
            if (Loadouts.Num <= 0 || !Loadouts.Data)
                continue;
            int MemberIndex = TeamMembers[PickKey]++ % Loadouts.Num;
            GivenCount = GiveLoadoutContainer(PlayerController, Loadouts.Data + MemberIndex * BucketLoadoutSize + ItemLoadoutOff);
            BORON_LOG("[Boron][InvOverride] %s team=%d bucket=%d/%d member=%d items=%d\n", Mutator->Name.ToString().c_str(), (int)TeamIndex, BucketIndex, Buckets.Num, MemberIndex, GivenCount);
            continue;
        }

        auto LoadoutsOff = Mutator->GetOffset("InventoryLoadouts");
        auto TeamLoadoutsOff = Mutator->GetOffset("TeamLoadouts");
        if (LoadoutsOff == -1)
            continue;
        auto& Loadouts = GetFromOffset<FRawLoadoutArray>(Mutator, LoadoutsOff);
        if (Loadouts.Num <= 0 || !Loadouts.Data)
            continue;

        int LoadoutIndex = -1;
        if (TeamLoadoutsOff != -1)
        {
            auto& TeamLoadouts = GetFromOffset<FRawLoadoutArray>(Mutator, TeamLoadoutsOff);
            for (int j = 0; j < TeamLoadouts.Num && TeamLoadouts.Data; j++)
                if (TeamLoadouts.Data[j * 4] == TeamIndex)
                {
                    LoadoutIndex = TeamLoadouts.Data[j * 4 + 1];
                    break;
                }
        }
        if (LoadoutIndex < 0 || LoadoutIndex >= Loadouts.Num)
        {
            auto Found = TeamPicks.find(PickKey);
            LoadoutIndex = Found != TeamPicks.end() ? Found->second : rand() % Loadouts.Num;
        }
        TeamPicks[PickKey] = LoadoutIndex;
        GivenCount = GiveLoadoutContainer(PlayerController, Loadouts.Data + LoadoutIndex * ContainerSize);
        BORON_LOG("[Boron][InvOverride] %s team=%d loadout=%d/%d items=%d\n", Mutator->Name.ToString().c_str(), (int)TeamIndex, LoadoutIndex, Loadouts.Num, GivenCount);
    }
    Mutators.Free();
}

void AFortPlayerControllerAthena::ServerAttemptAircraftJump_(UObject* Context, FFrame& Stack)
{
    if (VersionInfo.FortniteVersion >= 33 && ServerAttemptAircraftJump_OG && !LategameConfig::bLateGame)
    {
        auto bIsCompCtx = Context->IsA(FindClass("FortControllerComponent_Aircraft"));
        auto JumpPC = bIsCompCtx ? (AFortPlayerControllerAthena*)((UActorComponent*)Context)->GetOwner() : (AFortPlayerControllerAthena*)Context;
        BORON_LOG("[Boron][Jump] CH6 native jump: inAircraft=%d pawn=%p\n", JumpPC ? (int)JumpPC->IsInAircraft() : -1, JumpPC ? (void*)JumpPC->Pawn : nullptr);
        ServerAttemptAircraftJump_OG(Context, Stack);
        BORON_LOG("[Boron][Jump] CH6 native jump done: inAircraft=%d pawn=%p\n", JumpPC ? (int)JumpPC->IsInAircraft() : -1, JumpPC ? (void*)JumpPC->Pawn : nullptr);
        if (bIsCompCtx && JumpPC && JumpPC->IsInAircraft() && !JumpPC->Pawn)
        {
            static bool bLoggedImpl = false;
            if (!bLoggedImpl)
            {
                bLoggedImpl = true;
                BORON_LOG("[Boron][Jump] CH6 jump impl rva=0x%llX\n", (unsigned long long)((uint64)(*(void***)Context)[0x590 / 8] - Memcury::PE::GetModuleBase()));
            }
            if (auto KickFn = Context->GetFunction("KickFromAircraft"))
                Context->ProcessEvent(KickFn, nullptr);
            auto SkyPawn = (AFortPlayerPawnAthena*)JumpPC->MyFortPawn;
            bool bWasSkydiving = SkyPawn && SkyPawn->HasbIsSkydiving() ? (bool)SkyPawn->bIsSkydiving : false;
            if (SkyPawn && !bWasSkydiving)
                SkyPawn->BeginSkydiving(true);
            if (SkyPawn)
            {
                SkyPawn->ForceNetUpdate();
                if (auto RestartFn = JumpPC->GetFunction("ClientRestart"))
                {
                    struct { void* NewPawn; } RestartParams{ (void*)SkyPawn };
                    JumpPC->ProcessEvent(RestartFn, &RestartParams);
                }
                BORON_LOG("[Boron][Jump] CH6 ClientRestart sent pawn=%p\n", (void*)SkyPawn);
            }
            BORON_LOG("[Boron][Jump] CH6 KickFromAircraft fallback: inAircraft=%d pawn=%p skydiving %d -> %d health=%.1f z=%.0f\n", (int)JumpPC->IsInAircraft(), (void*)JumpPC->Pawn,
                   (int)bWasSkydiving, SkyPawn && SkyPawn->HasbIsSkydiving() ? (int)SkyPawn->bIsSkydiving : -1, SkyPawn ? SkyPawn->GetHealth() : -1.f,
                   SkyPawn ? SkyPawn->K2_GetActorLocation().Z : 0.0);
        }
        return;
    }

    FRotator Rotation;
    Stack.StepCompiledIn(&Rotation);
    Stack.IncrementCode();

    AFortPlayerControllerAthena* PlayerController = nullptr;
    auto GameMode = (AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode;
    auto GameState = (AFortGameStateAthena*)GameMode->GameState;

    if (VersionInfo.FortniteVersion >= 11.00 || LategameConfig::bLateGame)
    {
        auto bIsComp = Context->IsA(FindClass("FortControllerComponent_Aircraft"));
        if (bIsComp)
            PlayerController = (AFortPlayerControllerAthena*)((UActorComponent*)Context)->GetOwner();
        else
            PlayerController = (AFortPlayerControllerAthena*)Context;

        static int JumpN = 0;
        JumpN++;

        auto AircraftComp = PlayerController->GetAircraftComponent();
        void* CurAircraft = (AircraftComp && AircraftComp->HasCurrentAircraft()) ? (void*)AircraftComp->CurrentAircraft : nullptr;

        BORON_LOG("[Boron][Jump] #%d inAircraft=%d comp=%p currentAircraft=%p pawn=%p\n",
               JumpN, (int)PlayerController->IsInAircraft(), (void*)AircraftComp, CurAircraft, (void*)PlayerController->Pawn);

        if ((VersionInfo.EngineVersion >= 5.4 || VersionInfo.FortniteVersion == 15.30 || VersionInfo.FortniteVersion == 16.40 || VersionInfo.FortniteVersion == 17.20) && !PlayerController->IsInAircraft())
        {
            BORON_LOG("[Boron][Jump] #%d ignored - not in aircraft\n", JumpN);
            if ((VersionInfo.FortniteVersion == 16.40 || VersionInfo.FortniteVersion == 17.20) && PlayerController->Pawn)
                if (auto RestartFn = PlayerController->GetFunction("ClientRestart"))
                {
                    struct { void* NewPawn; } RestartParams{ (void*)PlayerController->Pawn };
                    PlayerController->ProcessEvent(RestartFn, &RestartParams);
                }
            return;
        }

        PlayerController->StateName = FName(L"Inactive");

        if (PlayerController->Pawn)
            PlayerController->UnPossess(PlayerController->Pawn);

        GameMode->RestartPlayer(PlayerController);
        if ((VersionInfo.FortniteVersion == 16.40 || VersionInfo.FortniteVersion == 17.20) && PlayerController->Pawn)
            if (auto RestartFn = PlayerController->GetFunction("ClientRestart"))
            {
                struct { void* NewPawn; } RestartParams{ (void*)PlayerController->Pawn };
                PlayerController->ProcessEvent(RestartFn, &RestartParams);
            }

        BORON_LOG("[Boron][Jump] #%d after restart pawn=%p myFortPawn=%p\n",
               JumpN, (void*)PlayerController->Pawn, (void*)PlayerController->MyFortPawn);
        // PlayerController->ServerRestartPlayer();
        PlayerController->SetControlRotation(Rotation);

        if ((VersionInfo.FortniteVersion == 15.30 || VersionInfo.FortniteVersion == 16.40 || VersionInfo.FortniteVersion == 17.20) && !LategameConfig::bLateGame && CurAircraft && PlayerController->MyFortPawn)
            PlayerController->MyFortPawn->K2_SetActorLocation(((AActor*)CurAircraft)->K2_GetActorLocation(), false, nullptr, true);

        if (PlayerController->MyFortPawn)
        {
            // PlayerController->MyFortPawn->BeginSkydiving(true);
            // PlayerController->MyFortPawn->SetHealth(100.f);
        }
    }
    else
    {
        static auto ServerAttemptAircraftJumpOG = (void (*)(AFortPlayerControllerAthena*, FRotator&))((AFortPlayerControllerAthena*)Context)->Vft[ServerAttemptAircraftJumpVft];

        ServerAttemptAircraftJumpOG((AFortPlayerControllerAthena*)Context, Rotation);
    }

    if (LategameConfig::bLateGame)
    {
        GiveLateGameShield(PlayerController->MyFortPawn);
        auto Aircraft = GameState->HasAircrafts() ? GameState->Aircrafts[0] : (GameState->HasAircraft() ? GameState->Aircraft : nullptr);
        if (!Aircraft) // gamephaselogic builds
        {
            auto GamePhaseLogic = UFortGameStateComponent_BattleRoyaleGamePhaseLogic::Get(UWorld::GetWorld());

            Aircraft = GamePhaseLogic->Aircrafts_GameState[0].Get();
        }

        FVector AircraftLocation = Aircraft->K2_GetActorLocation();

        float Angle = (float)rand() / 5215.03002625f;
        float Radius = (float)(rand() % 1000);

        float OffsetX = cosf(Angle) * Radius;
        float OffsetY = sinf(Angle) * Radius;

        FVector Offset;
        Offset.X = OffsetX;
        Offset.Y = OffsetY;
        Offset.Z = 0.0f;

        FVector NewLoc = AircraftLocation + Offset;

        PlayerController->MyFortPawn->K2_SetActorLocation(NewLoc, false, nullptr, true);
    }
}

static bool GuardedEquip(AFortPlayerPawnAthena* Pawn, const UFortWeaponItemDefinition* Def, FGuid Guid, FGuid Tracker)
{
    FCrashReporter::bSEHGuard = true;
    bool ok = true;
    gLastExecCode = 0;
    gLastExecFaultAddr = 0;
    gLastExecFaultOp = 0;
    __try
    {
        Pawn->EquipWeaponDefinition(Def, Guid, Tracker, false);
    }
    __except (ExecFilter(GetExceptionInformation()))
    {
        ok = false;
    }
    FCrashReporter::bSEHGuard = false;
    return ok;
}

static AActor* ReadOffhandWeapon(UObject* Offhand, uint32 Offset)
{
    if (!Offhand || Offset == (uint32)-1)
        return nullptr;

    auto Address = __int64(Offhand) + Offset;
    return Offsets::Is3400() ? *(AActor**)Address : (AActor*)((TWeakObjectPtr<AActor>*)Address)->Get();
}

static bool GuardedServerExecute(void* Fn, void* Def, void* Item, void* PC, bool* Ret)
{
    FCrashReporter::bSEHGuard = true;
    bool ok = true;
    __try
    {
        bool r = ((bool (*)(void*, void*, void*))Fn)(Def, Item, PC);
        if (Ret)
            *Ret = r;
    }
    __except (ExecFilter(GetExceptionInformation()))
    {
        ok = false;
    }
    FCrashReporter::bSEHGuard = false;
    return ok;
}

void AFortPlayerControllerAthena::ServerExecuteInventoryItem_(UObject* Context, FFrame& Stack)
{
    if (VersionInfo.EngineVersion >= 5.4)
    {
        FGuid RequestedGuid = *(FGuid*)Stack.Locals;

        if (ServerExecuteInventoryItem_OG)
            ServerExecuteInventoryItem_OG(Context, Stack);

        auto PC = (AFortPlayerControllerAthena*)Context;
        auto NativePawn = PC ? PC->MyFortPawn : nullptr;

        if (!NativePawn || !PC->WorldInventory || PC->IsInAircraft())
            return;

        auto CurrentWeap = (AFortWeapon*)NativePawn->CurrentWeapon;
        if (CurrentWeap && CurrentWeap->ItemEntryGuid == RequestedGuid)
            return;

        auto entry = PC->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& en) { return en.ItemGuid == RequestedGuid; }, FFortItemEntry::Size());

        if (!entry || !entry->ItemDefinition)
            return;

        UFortItemDefinition* RealDef = (UFortItemDefinition*)entry->ItemDefinition;
        auto UncastedDef = RealDef;

        if (auto Gadget = RealDef->Cast<UFortGadgetItemDefinition>())
            UncastedDef = Gadget->GetWeaponItemDefinition();

        auto ItemDefinition = UncastedDef ? UncastedDef->Cast<UFortWeaponItemDefinition>() : nullptr;
        if (!ItemDefinition)
            return;

        static bool loggedEquipFn = false;
        if (!loggedEquipFn)
        {
            loggedEquipFn = true;
            auto EquipFn = NativePawn->GetFunction("EquipWeaponDefinition");
            BORON_LOG("[Boron][Equip] CH5 EquipWeaponDefinition fn=%p exec=%p pawnClass=%s\n",
                   (void*)EquipFn, EquipFn ? EquipFn->ExecFunction : nullptr,
                   NativePawn->Class ? NativePawn->Class->Name.ToString().c_str() : "null");
        }

        auto RangedWeap = CurrentWeap && CurrentWeap->IsA(AFortWeaponRanged::StaticClass()) ? (AFortWeaponRanged*)CurrentWeap : nullptr;
        if (VersionInfo.FortniteVersion >= 32 && RangedWeap && RangedWeap->HasAmmoCount() && (FFortItemEntry::HasLoadedAmmo() || !FFortItemEntry::HasCount()))
        {
            auto OldGuid = CurrentWeap->ItemEntryGuid;
            auto OldEntry = PC->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& en) { return en.ItemGuid == OldGuid; }, FFortItemEntry::Size());
            if (Offsets::IsItemShape34() && OldEntry)
            {
                static UObject* OldLoadedCache = nullptr;
                auto OldItem = PC->WorldInventory->Inventory.ItemInstances.Search([&](UFortWorldItem* it) { return it->ItemEntry.ItemGuid == OldGuid; });
                if (auto OldSaved = (int32*)CH6Component(OldEntry, "FortItemComponentData_LoadedAmmo", &OldLoadedCache))
                    *OldSaved = RangedWeap->AmmoCount;
                if (auto OldItemSaved = OldItem ? (int32*)CH6Component(&(*OldItem)->ItemEntry, "FortItemComponentData_LoadedAmmo", &OldLoadedCache) : nullptr)
                    *OldItemSaved = RangedWeap->AmmoCount;
                PC->WorldInventory->Inventory.MarkItemDirty(*OldEntry);
            }
            else if (OldEntry && OldEntry->LoadedAmmo != RangedWeap->AmmoCount)
            {
                OldEntry->LoadedAmmo = RangedWeap->AmmoCount;
                auto OldItem = PC->WorldInventory->Inventory.ItemInstances.Search([&](UFortWorldItem* it) { return it->ItemEntry.ItemGuid == OldGuid; });
                if (OldItem)
                    (*OldItem)->ItemEntry.LoadedAmmo = RangedWeap->AmmoCount;
                PC->WorldInventory->UpdateEntry(*OldEntry);
            }
        }

        if (Offsets::IsSeason34() && CurrentWeap && CurrentWeap->EquippedAbilitySetHandles.Num())
        {
            for (int i = 0; i < CurrentWeap->EquippedAbilitySetHandles.Num(); i++)
                UFortKismetLibrary::UnequipFortAbilitySet(CurrentWeap->EquippedAbilitySetHandles.Get(i, FFortAbilitySetHandle::Size()));
            CurrentWeap->EquippedAbilitySetHandles.ResetNum();
        }

        bool eqOk = GuardedEquip(NativePawn, ItemDefinition, RequestedGuid, entry->HasTrackerGuid() ? entry->TrackerGuid : FGuid());
        auto NativeCW = NativePawn->CurrentWeapon;

        WeaponMods::Reapply((AFortWeapon*)NativeCW);
        if (Offsets::IsItemShape34() && NativeCW && NativeCW->Class && NativeCW->Class->Name.ToString().find("DualWield") != std::string::npos)
        {
            static auto OffhandClass = FindClass("FortOffhandComponent");
            auto Offhand = OffhandClass ? NativePawn->GetComponentByClass((UClass*)OffhandClass) : nullptr;
            bool bAdded = false;
            if (!Offhand && OffhandClass)
            {
                Offhand = (UActorComponent*)NPCConversation::AddComponent(NativePawn, (UClass*)OffhandClass, false);
                bAdded = Offhand != nullptr;
            }
            if (bAdded)
            {
                NPCConversation::FParams Params;
                if (NPCConversation::Prepare(Params, Offhand, "OnWeaponEquipped"))
                {
                    if (auto NewWeapon = Params.Param("NewWeapon"))
                        *(AActor**)NewWeapon = NativeCW;
                    NPCConversation::TryProcessEvent(Offhand, Params.Fn, Params.Data.data());
                }
            }
            if (Offhand)
            {
                static auto CurOffhandOff = Offhand->GetOffset("CurrentEquippedOffhandWeapon");
                if (CurOffhandOff != (uint32)-1 && !ReadOffhandWeapon(Offhand, CurOffhandOff))
                {
                    static UObject* LinkRuntimeCache = nullptr;
                    auto PrimaryItem = PC->WorldInventory->Inventory.ItemInstances.Search([&](UFortWorldItem* it) { return it->ItemEntry.ItemGuid == RequestedGuid; });
                    auto LinkedGuid = PrimaryItem ? (FGuid*)CH6Component(&(*PrimaryItem)->ItemEntry, "FortItemComponentData_ItemLinkingRuntime", &LinkRuntimeCache) : nullptr;
                    auto LinkedItem = LinkedGuid ? PC->WorldInventory->Inventory.ItemInstances.Search([&](UFortWorldItem* it) { return it->ItemEntry.ItemGuid == *LinkedGuid; }) : nullptr;
                    if (LinkedItem && Offsets::EquipOffhandItem())
                        ((void (*)(UActorComponent*, UFortWorldItem*))(Memcury::PE::GetModuleBase() + Offsets::EquipOffhandItem()))(Offhand, *LinkedItem);
                    BORON_LOG("[Boron][DualWield] EquipOffhandItem linked=%p offhandWeapon=%p\n", LinkedItem ? (void*)*LinkedItem : nullptr, (void*)ReadOffhandWeapon(Offhand, CurOffhandOff));
                }
                auto OffhandActor = ReadOffhandWeapon(Offhand, CurOffhandOff);
                static auto PairedOffset = NativeCW->GetOffset("PairedWeapon");
                static auto DualWieldClass = FindClass("FortWeaponRanged_DualWieldable");
                if (OffhandActor && OffhandActor != NativeCW && PairedOffset != (uint32)-1 && OffhandActor->IsA((UClass*)DualWieldClass))
                {
                    auto PrimaryPaired = (TWeakObjectPtr<AActor>*)(__int64(NativeCW) + PairedOffset);
                    auto OffhandPaired = (TWeakObjectPtr<AActor>*)(__int64(OffhandActor) + PairedOffset);
                    if (PrimaryPaired->Get() != OffhandActor || OffhandPaired->Get() != NativeCW)
                    {
                        *PrimaryPaired = TWeakObjectPtr<AActor>(OffhandActor);
                        *OffhandPaired = TWeakObjectPtr<AActor>(NativeCW);
                        NativeCW->ForceNetUpdate();
                        OffhandActor->ForceNetUpdate();
                        BORON_LOG("[Boron][DualWield] paired primary=%p offhand=%p\n", (void*)NativeCW, (void*)OffhandActor);
                    }
                }
            }
            static int DualLogs = 0;
            auto RoleOff = NativeCW->GetOffset("DualWieldRole");
            auto PairedOff = NativeCW->GetOffset("PairedWeapon");
            auto OffhandOff = Offhand ? Offhand->GetOffset("CurrentEquippedOffhandWeapon") : (uint32)-1;
            if (DualLogs++ < 15 && RoleOff != (uint32)-1 && PairedOff != (uint32)-1)
            {
                auto Role = *(uint8*)(__int64(NativeCW) + RoleOff);
                auto Paired = (TWeakObjectPtr<AActor>*)(__int64(NativeCW) + PairedOff);
                BORON_LOG("[Boron][DualWield] %s role=%d paired=%p cls=%p offhandComp=%p added=%d offhandWeapon=%p\n", NativeCW->Class->Name.ToString().c_str(), Role, (void*)Paired->Get(), (void*)OffhandClass, (void*)Offhand, bAdded, (void*)ReadOffhandWeapon(Offhand, OffhandOff));
            }
        }

        if (Offsets::IsSeason34() && NativeCW)
        {
            static int MMELogs = 0;
            if (MMELogs < 10 && NativeCW->Class && NativeCW->Class->Name.ToString().find("RocketDrill") != std::string::npos)
            {
                MMELogs++;
                static UObject* Registry = nullptr;
                for (int i = 0; !Registry && i < TUObjectArray::Num(); i++)
                {
                    auto Object = (UObject*)TUObjectArray::GetObjectByIndex(i);
                    if (Object && Object->Class && Object->Class->Name.ToString() == "FortMovementMode_ExtRegistry" && Object->Name.ToString().find("Default__") == std::string::npos)
                        Registry = Object;
                }
                auto SetNum = Registry ? *(int32*)(__int64(Registry) + 0x28 + 8) - *(int32*)(__int64(Registry) + 0x28 + 0x34) : -1;
                auto MapNum = Registry ? *(int32*)(__int64(Registry) + 0x78 + 8) - *(int32*)(__int64(Registry) + 0x78 + 0x34) : -1;
                auto PawnMapNum = *(int32*)(__int64(NativePawn) + 0x1DC0 + 8) - *(int32*)(__int64(NativePawn) + 0x1DC0 + 0x34);
                BORON_LOG("[Boron][MME] drill equip registry=%p regSet=%d regMap=%d pawnMap=%d moveComp=%s\n", (void*)Registry, SetNum, MapNum, PawnMapNum, NativePawn->CharacterMovement && NativePawn->CharacterMovement->Class ? NativePawn->CharacterMovement->Class->Name.ToString().c_str() : "null");
            }
        }
        if ((Offsets::FortniteCL == 39768313 || Offsets::IsItemShape34()) && NativeCW && NativeCW->IsA(AFortWeaponRanged::StaticClass()) && ((AFortWeaponRanged*)NativeCW)->HasAmmoCount())
        {
            auto NewWeap = (AFortWeaponRanged*)NativeCW;
            auto NewGuid = NewWeap->ItemEntryGuid;
            auto NewEntry = PC->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& en) { return en.ItemGuid == NewGuid; }, FFortItemEntry::Size());
            static UObject* LoadedAmmoCache = nullptr;
            auto Saved = NewEntry ? (int32*)CH6Component(NewEntry, "FortItemComponentData_LoadedAmmo", &LoadedAmmoCache) : nullptr;
            static int AmmoLogs = 0;
            if (AmmoLogs++ < 30)
                BORON_LOG("[Boron][AmmoSwap] %s weapon=%d saved=%d\n", RealDef->Name.ToString().c_str(), NewWeap->AmmoCount, Saved ? *Saved : -1);
            if (Saved && NewWeap->AmmoCount != *Saved)
            {
                NewWeap->AmmoCount = *Saved;
                NewWeap->ForceNetUpdate();
            }
        }

        static int nx = 0;
        if (Utils::LogBudget(nx, 25, "[Equip] CH5 equip"))
        {
            auto imgBase = (uint64_t)GetModuleHandleW(nullptr);
            BORON_LOG("[Boron][Equip] CH5 equip #%d def=%s ok=%d CurrentWeapon=%p (%s) | exc=%08X at=%llX(rva %llX) badAddr=%llX pawn=%p def=%p\n", nx,
                   RealDef->Name.ToString().c_str(), (int)eqOk, (void*)NativeCW,
                   NativeCW && NativeCW->Class ? NativeCW->Class->Name.ToString().c_str() : "null",
                   gLastExecCode, (unsigned long long)gLastExecFaultAddr,
                   (unsigned long long)(gLastExecFaultAddr ? gLastExecFaultAddr - imgBase : 0),
                   (unsigned long long)gLastExecFaultOp, (void*)NativePawn, (void*)ItemDefinition);

            static bool loggedEquipStack = false;
            if (!eqOk && gLastExecStackN && !loggedEquipStack)
            {
                loggedEquipStack = true;
                char StackText[256] = {};
                int Used = 0;
                for (int si = 0; si < gLastExecStackN && Used < 230; si++)
                    Used += sprintf_s(StackText + Used, sizeof(StackText) - Used, " %llX", (unsigned long long)(gLastExecStack[si] - imgBase));
                BORON_LOG("[Boron][Equip] fault stack (rva):%s\n", StackText);
            }
        }

        return;
    }

    FGuid ItemGuid;
    Stack.StepCompiledIn(&ItemGuid);
    Stack.IncrementCode();

    auto PlayerController = (AFortPlayerControllerAthena*)Context;

    if (VersionInfo.EngineVersion >= 5.4)
    {
        static int ex = 0;
        if (ex++ < 20)
        {
            auto probeEntry = PlayerController && PlayerController->WorldInventory
                ? PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& en) { return en.ItemGuid == ItemGuid; }, FFortItemEntry::Size())
                : nullptr;
            BORON_LOG("[Boron][Equip] ServerExecuteInventoryItem #%d def=%s pawn=%p\n", ex,
                   probeEntry && probeEntry->ItemDefinition ? probeEntry->ItemDefinition->Name.ToString().c_str() : "null",
                   (void*)(PlayerController ? PlayerController->MyFortPawn : nullptr));
        }
    }

    if (!PlayerController || !PlayerController->MyFortPawn)
        return;

    auto entry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry) { return entry.ItemGuid == ItemGuid; }, FFortItemEntry::Size());

    if (!entry)
        return;

   
    // ServerExecute (UFortItemDefinition vtable)  Pre-5.4 keeps the original equip i think? plz sm1 help idk bro :sob:.
    if (VersionInfo.EngineVersion >= 5.4)
    {
        UFortWorldItem* Item = nullptr;
        for (auto& Inst : PlayerController->WorldInventory->Inventory.ItemInstances)
            if (Inst && Inst->ItemEntry.ItemGuid == ItemGuid)
            {
                Item = Inst;
                break;
            }

        static bool once = false;
        if (!once) { once = true; BORON_LOG("[Boron][Equip] CH5 ServerExecute path: item=%p def=%p\n", (void*)Item, (void*)(Item ? Item->ItemEntry.ItemDefinition : nullptr)); }

        if (Item && Item->ItemEntry.ItemDefinition)
        {
            UFortItemDefinition* RealDef = (UFortItemDefinition*)Item->ItemEntry.ItemDefinition;
            auto UncastedDef = RealDef;
            if (auto Gadget = RealDef->Cast<UFortGadgetItemDefinition>())
                UncastedDef = Gadget->GetWeaponItemDefinition();

            static const uint32_t ServerExecuteIdx = VersionInfo.FortniteVersion >= 32.00 ? 0x9C : 0x99;

            auto WorldDef = UncastedDef ? UncastedDef->Cast<UFortWorldItemDefinition>() : nullptr;

            static bool vftDumped = false;
            if (!vftDumped && WorldDef)
            {
                vftDumped = true;

                auto base = (uint64_t)GetModuleHandleW(nullptr);
                BORON_LOG("[Boron][Equip] vft dump for %s  imageBase=%llX peVftIdx=%llu\n",
                       WorldDef->Name.ToString().c_str(), (unsigned long long)base,
                       (unsigned long long)Offsets::ProcessEventVft);

                int lastValid = -1;
                for (int i = 0; i < 0x140; i++)
                {
                    auto p = (uint64_t)WorldDef->Vft[i];

                    if (p > base && p < base + 0x10000000)
                        lastValid = i;
                }

                BORON_LOG("[Boron][Equip] vft lastValidIdx=0x%X\n", lastValid);

                for (int i = 0x90; i <= 0xA2; i++)
                    BORON_LOG("[Boron][Equip]   vft[0x%X]=%p rva=%llX\n", i, WorldDef->Vft[i],
                           (unsigned long long)((uint64_t)WorldDef->Vft[i] - base));
            }

            bool eqOk = false;
            bool execRet = false;
            void* ExecFn = nullptr;

            if (WorldDef && PlayerController->MyFortPawn)
            {
                ExecFn = WorldDef->Vft[ServerExecuteIdx];

                if (ExecFn)
                    eqOk = GuardedServerExecute(ExecFn, WorldDef, Item, PlayerController, &execRet);
            }

            static int sx = 0;
            if (sx++ < 20)
            {
                auto CW = PlayerController->MyFortPawn ? PlayerController->MyFortPawn->CurrentWeapon : nullptr;
                auto base = (uint64_t)GetModuleHandleW(nullptr);
                BORON_LOG("[Boron][Equip] serverExec def=%s idx=0x%X ok=%d ret=%d CW=%p | exc=%08X at=%llX(rva %llX) badAddr=%llX item=%p pawn=%p\n",
                       UncastedDef ? UncastedDef->Name.ToString().c_str() : "nullDef", ServerExecuteIdx,
                       (int)eqOk, (int)execRet, (void*)CW,
                       gLastExecCode, (unsigned long long)gLastExecFaultAddr,
                       (unsigned long long)(gLastExecFaultAddr ? gLastExecFaultAddr - base : 0),
                       (unsigned long long)gLastExecFaultOp, (void*)Item,
                       (void*)PlayerController->MyFortPawn);
            }

            static FGuid lastEquipGuid{};
            if (memcmp(&lastEquipGuid, &ItemGuid, sizeof(FGuid)) != 0)
            {
                lastEquipGuid = ItemGuid;
                PlayerController->ClientEquipItem(ItemGuid, true);
            }
        }
        return;
    }

    UFortItemDefinition* RealDef = (UFortItemDefinition*)entry->ItemDefinition;
    auto UncastedDef = RealDef;

    if (auto Gadget = RealDef->Cast<UFortGadgetItemDefinition>())
        UncastedDef = Gadget->GetWeaponItemDefinition();

    auto ItemDefinition = UncastedDef->Cast<UFortWeaponItemDefinition>();
    if (!ItemDefinition)
        return;

    auto Weapon = PlayerController->MyFortPawn->EquipWeaponDefinition(ItemDefinition, ItemGuid, entry->HasTrackerGuid() ? entry->TrackerGuid : FGuid(), false);

    if (Weapon && VersionInfo.EngineVersion >= 5.4)
        WeaponMods::Reapply((AFortWeapon*)Weapon);
    if (VersionInfo.FortniteVersion <= 2.5)
    {
        static auto BuildingToolClass = FindClass("FortWeap_BuildingTool");
        if (Weapon->IsA(BuildingToolClass))
        {
            static auto RoofPiece = FindObject<UFortItemDefinition>(L"/Game/Items/Weapons/BuildingTools/BuildingItemData_RoofS.BuildingItemData_RoofS");
            static auto FloorPiece = FindObject<UFortItemDefinition>(L"/Game/Items/Weapons/BuildingTools/BuildingItemData_Floor.BuildingItemData_Floor");
            static auto WallPiece = FindObject<UFortItemDefinition>(L"/Game/Items/Weapons/BuildingTools/BuildingItemData_Wall.BuildingItemData_Wall");
            static auto StairPiece = FindObject<UFortItemDefinition>(L"/Game/Items/Weapons/BuildingTools/BuildingItemData_Stair_W.BuildingItemData_Stair_W");

            static auto RoofMetadata = FindObject<UObject>(L"/Game/Building/EditModePatterns/Roof/EMP_Roof_RoofC.EMP_Roof_RoofC");
            static auto StairMetadata = FindObject<UObject>(L"/Game/Building/EditModePatterns/Stair/EMP_Stair_StairW.EMP_Stair_StairW");
            static auto WallMetadata = FindObject<UObject>(L"/Game/Building/EditModePatterns/Wall/EMP_Wall_Solid.EMP_Wall_Solid");
            static auto FloorMetadata = FindObject<UObject>(L"/Game/Building/EditModePatterns/Floor/EMP_Floor_Floor.EMP_Floor_Floor");

            static auto DefaultMetadataOffset = Weapon->GetOffset("DefaultMetadata");
            static auto OnRep_DefaultMetadata = Weapon->GetFunction("OnRep_DefaultMetadata");

            if (ItemDefinition == RoofPiece)
                GetFromOffset<const UObject*>(Weapon, DefaultMetadataOffset) = RoofMetadata;
            else if (ItemDefinition == StairPiece)
                GetFromOffset<const UObject*>(Weapon, DefaultMetadataOffset) = StairMetadata;
            else if (ItemDefinition == WallPiece)
                GetFromOffset<const UObject*>(Weapon, DefaultMetadataOffset) = WallMetadata;
            else if (ItemDefinition == FloorPiece)
                GetFromOffset<const UObject*>(Weapon, DefaultMetadataOffset) = FloorMetadata;

            Weapon->ProcessEvent(OnRep_DefaultMetadata, nullptr);
        }
    }

    if (auto DecoTool = Weapon->Cast<AFortDecoTool>())
    {
        DecoTool->SetDecoObjectPreview(ItemDefinition, true);
        if (!AFortDecoTool::SetDecoObjectPreview__Ptr)
            DecoTool->ItemDefinition = ItemDefinition;

        if (auto ContextTrapTool = Weapon->Cast<AFortDecoTool_ContextTrap>())
            ContextTrapTool->ContextTrapItemDefinition = (UFortContextTrapItemDefinition*)ItemDefinition;
    }
    Weapon->ForceNetUpdate();

    if (PlayerController->MyFortPawn->HasVehicleInputComponent())
    {
        if (auto Gadget = RealDef->Cast<UFortGadgetItemDefinition>())
        {
            if (!Gadget->bValidForLastEquipped)
                return;
        }
        else if (!ItemDefinition->bValidForLastEquipped)
            return;

        *(FGuid*)(__int64(&PlayerController->MyFortPawn->VehicleInputComponent) - 0x20) = ItemGuid;
    }
}

void AFortPlayerControllerAthena::ServerExecuteInventoryWeapon(UObject* Context, FFrame& Stack)
{
    AFortWeapon* Weapon;
    Stack.StepCompiledIn(&Weapon);
    Stack.IncrementCode();

    auto PlayerController = (AFortPlayerControllerAthena*)Context;
    if (!PlayerController)
        return;

    auto entry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry) { return entry.ItemGuid == Weapon->ItemEntryGuid; }, FFortItemEntry::Size());

    if (!entry || !PlayerController->MyFortPawn)
        return;

    UFortItemDefinition* RealDef = (UFortItemDefinition*)entry->ItemDefinition;
    auto UncastedDef = RealDef;

    if (auto Gadget = RealDef->Cast<UFortGadgetItemDefinition>())
        UncastedDef = Gadget->GetWeaponItemDefinition();

    auto ItemDefinition = UncastedDef->Cast<UFortWeaponItemDefinition>();
    if (!ItemDefinition)
        return;

    PlayerController->MyFortPawn->EquipWeaponDefinition(ItemDefinition, entry->ItemGuid, entry->HasTrackerGuid() ? entry->TrackerGuid : FGuid(), false);

    if (auto DecoTool = Weapon->Cast<AFortDecoTool>())
    {
        DecoTool->SetDecoObjectPreview(ItemDefinition, true);
        if (!AFortDecoTool::SetDecoObjectPreview__Ptr)
            DecoTool->ItemDefinition = ItemDefinition;

        if (auto ContextTrapTool = Weapon->Cast<AFortDecoTool_ContextTrap>())
            ContextTrapTool->ContextTrapItemDefinition = (UFortContextTrapItemDefinition*)ItemDefinition;
    }
    Weapon->ForceNetUpdate();

    if (PlayerController->MyFortPawn->HasVehicleInputComponent())
    {
        if (auto Gadget = RealDef->Cast<UFortGadgetItemDefinition>())
        {
            if (!Gadget->bValidForLastEquipped)
                return;
        }
        else if (!ItemDefinition->bValidForLastEquipped)
            return;

        *(FGuid*)(__int64(&PlayerController->MyFortPawn->VehicleInputComponent) - 0x20) = entry->ItemGuid;
    }
}

bool CanBePlacedByPlayer(TSubclassOf<AActor> BuildClass)
{
    return ((ABuildingSMActor*)BuildClass->GetDefaultObj())->bIsPlayerBuildable;
    /*auto GameState = ((AFortGameStateAthena*)UWorld::GetWorld()->GameState);
    static auto HasAllPlayerBuildableClasses = GameState->HasAllPlayerBuildableClasses();
    return HasAllPlayerBuildableClasses ? GameState->AllPlayerBuildableClasses.Search([BuildClass](TSubclassOf<AActor> Class)
        { return Class == BuildClass; }) != 0 : true;*/
}

uint64_t CantBuild_ = 0;
uint64_t CanAffordToPlaceBuildableClass_;
uint64_t PayBuildableClassPlacementCost_;
uint64_t CanPlaceBuildableClassInStructuralGrid_;
void AFortPlayerControllerAthena::ServerCreateBuildingActor(UObject* Context, FFrame& Stack)
{
    TSubclassOf<AActor> BuildingClass;
    FVector BuildLoc;
    FRotator BuildRot;
    bool bMirrored;
    auto PlayerController = (AFortPlayerControllerAthena*)Context;

    if (VersionInfo.EngineVersion >= 5.4)
    {
        static bool once = false;
        if (!once) { once = true; BORON_LOG("[Boron][RpcProbe] ServerCreateBuildingActor exec FIRED\n"); }
    }

    struct _Pad_0xC
    {
        uint8_t Padding[0xC];
    };
    struct _Pad_0x18
    {
        uint8_t Padding[0x18];
    };

    FBuildingClassData BuildingClassData;
    if (VersionInfo.FortniteVersion >= 8.30)
    {
        struct FCreateBuildingActorData
        {
            uint32_t BuildingClassHandle;
            _Pad_0xC BuildLoc;
            _Pad_0xC BuildRot;
            bool bMirrored;
            uint8_t Pad_1[0x3];
            float SyncKey;
            uint8 Pad_2[0x4];
            FBuildingClassData BuildingClassData;
        };
        struct FCreateBuildingActorData_New
        {
            uint32_t BuildingClassHandle;
            uint8_t Pad_1[0x4];
            _Pad_0x18 BuildLoc;
            _Pad_0x18 BuildRot;
            bool bMirrored;
            uint8_t Pad_2[0x3];
            float SyncKey;
            FBuildingClassData BuildingClassData;
        };

        if (VersionInfo.EngineVersion >= 5.4 && AFortGameStateAthena::BuildingClassMap.empty())
        {
            auto GS = (AFortGameStateAthena*)UWorld::GetWorld()->GameState;
            if (GS && GS->HasAllPlayerBuildableClassesIndexLookup())
                for (auto& [BClass, BHandle] : GS->AllPlayerBuildableClassesIndexLookup)
                    AFortGameStateAthena::BuildingClassMap[BHandle] = BClass;

            BORON_LOG("[Boron][Build] lazy BuildingClassMap populated: %zu entries\n", AFortGameStateAthena::BuildingClassMap.size());
        }

        if (VersionInfo.FortniteVersion >= 20.00)
        {
            FCreateBuildingActorData_New CreateBuildingData;
            Stack.StepCompiledIn(&CreateBuildingData);

            BuildLoc = *(FVector*)&CreateBuildingData.BuildLoc;
            BuildRot = *(FRotator*)&CreateBuildingData.BuildRot;
            bMirrored = CreateBuildingData.bMirrored;
            BuildingClassData = CreateBuildingData.BuildingClassData;

            BuildingClass = AFortGameStateAthena::BuildingClassMap[CreateBuildingData.BuildingClassHandle];
            if (!BuildingClass)
            {
                Stack.IncrementCode();
                return;
            }
        }
        else
        {
            FCreateBuildingActorData CreateBuildingData;
            Stack.StepCompiledIn(&CreateBuildingData);

            BuildLoc = *(FVector*)&CreateBuildingData.BuildLoc;
            BuildRot = *(FRotator*)&CreateBuildingData.BuildRot;
            bMirrored = CreateBuildingData.bMirrored;
            BuildingClassData = CreateBuildingData.BuildingClassData;

            BuildingClass = AFortGameStateAthena::BuildingClassMap[CreateBuildingData.BuildingClassHandle];
            if (!BuildingClass)
            {
                Stack.IncrementCode();
                return;
            }
        }
        BuildingClassData.BuildingClass = BuildingClass;
    }
    else
    {
        Stack.StepCompiledIn(&BuildingClassData);
        Stack.StepCompiledIn(&BuildLoc);
        Stack.StepCompiledIn(&BuildRot);
        Stack.StepCompiledIn(&bMirrored);

        auto GameState = (AFortGameStateAthena*)UWorld::GetWorld()->GameState;
        static auto HasAllPlayerBuildableClasses = GameState->HasAllPlayerBuildableClasses();
        if (HasAllPlayerBuildableClasses && !GameState->AllPlayerBuildableClasses.Contains(BuildingClassData.BuildingClass))
        {
            Stack.IncrementCode();
            return;
        }

        BuildingClass = BuildingClassData.BuildingClass;
    }
    Stack.IncrementCode();

    if (!BuildingClass)
        return;

    UFortWorldItem* Item = nullptr;
    auto Resource = UFortKismetLibrary::K2_GetResourceItemDefinition(((ABuildingSMActor*)BuildingClass->GetDefaultObj())->ResourceType);
    if (!GameRuleConfig::bInfiniteMats)
    {
        auto CanAffordToPlaceBuildableClass = (bool (*)(AFortPlayerControllerAthena*, FBuildingClassData))CanAffordToPlaceBuildableClass_;

        if (CanAffordToPlaceBuildableClass)
        {
            if (!CanAffordToPlaceBuildableClass(PlayerController, BuildingClassData))
                return;
        }
        else if (!PlayerController->bBuildFree)
        {

            auto ItemP = PlayerController->WorldInventory->Inventory.ItemInstances.Search([&](UFortWorldItem* entry) { return entry->ItemEntry.ItemDefinition == Resource; });

            if (!ItemP)
                return;

            Item = *ItemP;

            if (Item->ItemEntry.Count < 10)
                return;
        }
    }

    TArray<ABuildingSMActor*> RemoveBuildings;
    if (CantBuild_ && VersionInfo.FortniteVersion >= 27)
    {
        char _Unk_OutVar1;
        auto CantBuild = (__int64 (*)(UWorld*, TSubclassOf<AActor>&, _Pad_0x18, _Pad_0x18, bool, TArray<ABuildingSMActor*>*, char*))CantBuild_;

        if (CantBuild(UWorld::GetWorld(), BuildingClass, *(_Pad_0x18*)&BuildLoc, *(_Pad_0x18*)&BuildRot, bMirrored, &RemoveBuildings, &_Unk_OutVar1))
            return;
    }
    else if (CantBuild_)
    {
        char _Unk_OutVar1;
        auto CantBuild = (__int64 (*)(UWorld*, const UClass*, _Pad_0xC, _Pad_0xC, bool, TArray<ABuildingSMActor*>*, char*))CantBuild_;
        auto CantBuildNew = (__int64 (*)(UWorld*, const UClass*, _Pad_0x18, _Pad_0x18, bool, TArray<ABuildingSMActor*>*, char*))CantBuild_;

        if (VersionInfo.FortniteVersion >= 20.00 ? CantBuildNew(UWorld::GetWorld(), BuildingClass, *(_Pad_0x18*)&BuildLoc, *(_Pad_0x18*)&BuildRot, bMirrored, &RemoveBuildings, &_Unk_OutVar1)
                                                 : CantBuild(UWorld::GetWorld(), BuildingClass, *(_Pad_0xC*)&BuildLoc, *(_Pad_0xC*)&BuildRot, bMirrored, &RemoveBuildings, &_Unk_OutVar1))
            return;
    }

    for (auto& RemoveBuilding : RemoveBuildings)
        RemoveBuilding->K2_DestroyActor();
    RemoveBuildings.Free();

    static auto K2_SpawnBuildingActor = ABuildingSMActor::GetDefaultObj()->GetFunction("K2_SpawnBuildingActor");

    ABuildingSMActor* Building = nullptr;
    /*if (K2_SpawnBuildingActor)
    {
        FTransform SpawnTransform(BuildLoc, BuildRot);
        Building = ABuildingSMActor::K2_SpawnBuildingActor(PlayerController, BuildingClass, SpawnTransform, PlayerController, nullptr, false, false);
    }
    else*/
    Building = UWorld::SpawnActorUnfinished<ABuildingSMActor>(BuildingClass, BuildLoc, BuildRot, PlayerController);

    if (!Building)
        return;

    if (VersionInfo.FortniteVersion >= 33)
        Building->InitializeKismetSpawnedBuildingActor(Building, PlayerController, true, nullptr, true);
    else
    {
        Building->InitializeKismetSpawnedBuildingActor(Building, PlayerController, true, nullptr, false);
        UWorld::FinishSpawnActor(Building, BuildLoc, BuildRot);
    }

    static auto UpgradeLevelOffset = FBuildingClassData::StaticStruct()->GetOffset("UpgradeLevel");
    Building->CurrentBuildingLevel = VersionInfo.EngineVersion >= 5.3 ? *(uint8*)(__int64(&BuildingClassData) + UpgradeLevelOffset) : *(uint32*)(__int64(&BuildingClassData) + UpgradeLevelOffset);
    Building->OnRep_CurrentBuildingLevel();

    Building->SetMirrored(bMirrored);

    Building->bPlayerPlaced = true;

    if (VersionInfo.FortniteVersion >= 33)
    {
        static int bl = 0;
        if (bl++ < 10)
            BORON_LOG("[Boron][Build] placed %s hp%%=%.2f hp=%.0f/%.0f\n", BuildingClass->Name.ToString().c_str(), Building->GetHealthPercent(), Building->GetHealth(), Building->GetMaxHealth());
    }

    if (((AFortPlayerStateAthena*)PlayerController->PlayerState)->HasTeamIndex())
        Building->Team = ((AFortPlayerStateAthena*)PlayerController->PlayerState)->TeamIndex;

    if (Building->HasTeamIndex())
        Building->TeamIndex = Building->Team;

    if (!PlayerController->bBuildFree && !GameRuleConfig::bInfiniteMats)
    {
        auto PayBuildableClassPlacementCost = (int (*)(AFortPlayerControllerAthena*, FBuildingClassData))PayBuildableClassPlacementCost_;

        PayBuildableClassPlacementCost(PlayerController, BuildingClassData);
    }

    FGameplayTagContainer TargetTags{};

    auto Interface = (IGameplayTagAssetInterface*)Building->GetInterface(IGameplayTagAssetInterface::StaticClass());
    if (Interface)
    {
        auto GetOwnedGameplayTags = (void (*)(IGameplayTagAssetInterface*, FGameplayTagContainer*))Interface->Vft[0x2];
        GetOwnedGameplayTags(Interface, &TargetTags);
        // Interface->GetOwnedGameplayTags(&TargetTags);
    }

    PlayerController->GetQuestManager(1)->SendStatEvent(PlayerController, EFortQuestObjectiveStatEvent::GetBuild(), 1, Building);

    TargetTags.GameplayTags.Free();
    TargetTags.ParentTags.Free();
}

void SetEditingPlayer(ABuildingSMActor* _this, AFortPlayerStateAthena* NewEditingPlayer)
{
    if (_this->Role == 3 && (!_this->EditingPlayer || !NewEditingPlayer))
    {
        _this->SetNetDormancy(2 - (NewEditingPlayer != 0));
        _this->ForceNetUpdate();

        auto EditingPlayer = _this->EditingPlayer;
        if (EditingPlayer)
        {
            auto Handle = EditingPlayer->Owner;

            if (Handle)
                if (auto PlayerController = Handle->Cast<AFortPlayerControllerAthena>())
                {
                    _this->EditingPlayer = NewEditingPlayer;
                    _this->OnRep_EditingPlayer();
                    return;
                }
        }
        else
        {
            if (!NewEditingPlayer)
            {
                _this->EditingPlayer = NewEditingPlayer;
                _this->OnRep_EditingPlayer();
                return;
            }

            auto Handle = NewEditingPlayer->Owner;

            if (auto PlayerController = Handle->Cast<AFortPlayerControllerAthena>())
            {
                _this->EditingPlayer = NewEditingPlayer;
                _this->OnRep_EditingPlayer();
            }
        }
    }
}

void AFortPlayerControllerAthena::ServerBeginEditingBuildingActor(UObject* Context, FFrame& Stack)
{
    ABuildingSMActor* Building;
    Stack.StepCompiledIn(&Building);
    Stack.IncrementCode();
    auto PlayerController = (AFortPlayerControllerAthena*)Context;
    if (!PlayerController || !PlayerController->MyFortPawn || !Building->IsA<ABuildingSMActor>() /* || Building->Team != static_cast<AFortPlayerStateAthena*>(PlayerController->PlayerState)->TeamIndex*/)
        return;

    AFortPlayerStateAthena* PlayerState = (AFortPlayerStateAthena*)PlayerController->PlayerState;
    if (!PlayerState)
        return;

    auto PrevEditingPlayer = Building->EditingPlayer;
    SetEditingPlayer(Building, PlayerState);

    if (VersionInfo.FortniteVersion >= 33)
    {
        static int bn = 0;
        if (bn++ < 40)
            BORON_LOG("[Boron][Edit] begin %s weapon=%p prevEditor=%p self=%p nowEditor=%p\n", Building->Class->Name.ToString().c_str(), (void*)PlayerController->MyFortPawn->CurrentWeapon,
                   (void*)PrevEditingPlayer, (void*)PlayerState, (void*)Building->EditingPlayer);
    }

    if (!PlayerController->MyFortPawn->CurrentWeapon || !PlayerController->MyFortPawn->CurrentWeapon->IsA<AFortWeap_EditingTool>())
    {
        auto EditToolEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry) { return entry.ItemDefinition->Class == UFortEditToolItemDefinition::StaticClass(); },
                                                                                                  FFortItemEntry::Size());
        if (!EditToolEntry)
            return;

        PlayerController->MyFortPawn->EquipWeaponDefinition((UFortWeaponItemDefinition*)EditToolEntry->ItemDefinition, EditToolEntry->ItemGuid, EditToolEntry->HasTrackerGuid() ? EditToolEntry->TrackerGuid : FGuid(),
                                                            false);
    }

    if (!PlayerController->MyFortPawn->CurrentWeapon)
        return;

    if (auto EditTool = PlayerController->MyFortPawn->CurrentWeapon->Cast<AFortWeap_EditingTool>())
    {
        EditTool->EditActor = Building;
        EditTool->ForceNetUpdate();
        EditTool->OnRep_EditActor();
    }
}

uint64_t ReplaceBuildingActor_ = 0;
uint64_t InitializeBuildingActor_ = 0;
uint64_t PostInitializeSpawnedBuildingActor_ = 0;
void AFortPlayerControllerAthena::ServerEditBuildingActor(UObject* Context, FFrame& Stack)
{
    ABuildingSMActor* Building;
    TSubclassOf<AActor> NewClass;
    uint8 RotationIterations;
    bool bMirrored;
    Stack.StepCompiledIn(&Building);
    Stack.StepCompiledIn(&NewClass);
    Stack.StepCompiledIn(&RotationIterations);
    Stack.StepCompiledIn(&bMirrored);
    Stack.IncrementCode();
    auto PlayerController = (AFortPlayerControllerAthena*)Context;
    if ((!ReplaceBuildingActor_ || Offsets::Is3300()) && VersionInfo.FortniteVersion >= 33)
    {
        if (!PlayerController || !Building || !NewClass || !Building->IsA<ABuildingSMActor>() || (Building->EditingPlayer && Building->EditingPlayer != PlayerController->PlayerState) || Building->bDestroyed)
        {
            static int rn = 0;
            if (rn++ < 40)
                BORON_LOG("[Boron][Edit] REJECT pc=%p building=%p class=%p isSM=%d editor=%p self=%p destroyed=%d\n", (void*)PlayerController, (void*)Building, NewClass ? (void*)NewClass.operator->() : nullptr,
                       Building ? (int)Building->IsA<ABuildingSMActor>() : -1, Building ? (void*)Building->EditingPlayer : nullptr, PlayerController ? (void*)PlayerController->PlayerState : nullptr,
                       Building ? (int)Building->bDestroyed : -1);
            return;
        }

        SetEditingPlayer(Building, nullptr);

        // Thanks Lunar <3
        auto Loc = Building->K2_GetActorLocation();
        auto Rot = Building->K2_GetActorRotation();
        FVector Origin = Loc, Extent{};
        Building->GetActorBounds(false, &Origin, &Extent, false);
        const double OldX = Loc.X, OldY = Loc.Y, OldZ = Loc.Z, OldYaw = Rot.Yaw;
        Origin.X = round(Origin.X / 256.0) * 256.0;
        Origin.Y = round(Origin.Y / 256.0) * 256.0;
        const double Ang = (90.0 * RotationIterations) * 3.14159265358979323846 / 180.0;
        const double Dx = Loc.X - Origin.X, Dy = Loc.Y - Origin.Y;
        Loc.X = Origin.X + Dx * cos(Ang) - Dy * sin(Ang);
        Loc.Y = Origin.Y + Dx * sin(Ang) + Dy * cos(Ang);
        Rot.Yaw = fmod(Rot.Yaw + 90.0 * RotationIterations, 360.0);
        if (Rot.Yaw > 180.0)
            Rot.Yaw = Rot.Yaw - 360.0;
        else if (Rot.Yaw <= -180.0)
            Rot.Yaw = Rot.Yaw + 360.0;
        Loc.X = round(Loc.X);
        Loc.Y = round(Loc.Y);
        const float OldHealthPct = Building->GetHealthPercent();
        const bool bOldBuilding = Building->IsUnderConstruction();
        const bool bRebuild = bOldBuilding || OldHealthPct >= 0.99f;

        auto NewBuild = UWorld::SpawnActorUnfinished<ABuildingSMActor>(NewClass, Loc, Rot, PlayerController);
        if (!NewBuild)
        {
            printf("[Boron][Edit] spawn failed class=%s\n", NewClass->Name.ToString().c_str());
            return;
        }

        NewBuild->InitializeKismetSpawnedBuildingActor(NewBuild, PlayerController, bRebuild, Building, true);

        NewBuild->CurrentBuildingLevel = Building->CurrentBuildingLevel;
        NewBuild->OnRep_CurrentBuildingLevel();
        NewBuild->SetMirrored(bMirrored);
        if (!bRebuild)
        {
            NewBuild->ForceBuildingHealth(NewBuild->GetMaxHealth() * OldHealthPct);
            if (NewBuild->GetHealthPercent() > OldHealthPct + 0.01f)
                NewBuild->SetHealth(NewBuild->GetMaxHealth() * OldHealthPct);
        }
        NewBuild->bPlayerPlaced = true;
        NewBuild->Team = Building->Team;
        if (NewBuild->HasTeamIndex())
            NewBuild->TeamIndex = Building->Team;

        static int en = 0;
        if (en++ < 60)
        {
            auto NewLoc = NewBuild->K2_GetActorLocation();
            BORON_LOG("[Boron][Edit] %s -> %s rotIt=%d mirrored=%d hp%%=%.2f -> %.2f loc=(%.0f,%.0f,%.0f) yaw=%.0f origin=(%.0f,%.0f,%.0f) extent=(%.0f,%.0f,%.0f) newLoc=(%.0f,%.0f,%.0f) newYaw=%.0f\n", Building->Class->Name.ToString().c_str(), NewClass->Name.ToString().c_str(), (int)RotationIterations, (int)bMirrored, OldHealthPct, NewBuild->GetHealthPercent(), OldX, OldY, OldZ, OldYaw, (double)Origin.X, (double)Origin.Y, (double)Origin.Z, (double)Extent.X, (double)Extent.Y, (double)Extent.Z, (double)NewLoc.X, (double)NewLoc.Y, (double)NewLoc.Z, (double)Rot.Yaw);
        }
        Building->SilentDie(true);
        return;
    }


    if (!PlayerController || !Building || !NewClass || !Building->IsA<ABuildingSMActor>() || !CanBePlacedByPlayer(NewClass) || Building->EditingPlayer != PlayerController->PlayerState || Building->bDestroyed)
    {
        return;
    }

    SetEditingPlayer(Building, nullptr);

    auto ReplaceBuildingActor = (ABuildingSMActor * (*&)(ABuildingSMActor*, unsigned int, TSubclassOf<AActor>, unsigned int, int, bool, AFortPlayerControllerAthena*)) ReplaceBuildingActor_;
    auto ReplaceBuildingActor__New = (ABuildingSMActor * (*&)(ABuildingSMActor*, unsigned int, TSubclassOf<AActor>&, unsigned int, int, bool, AFortPlayerControllerAthena*)) ReplaceBuildingActor_;

    ABuildingSMActor* NewBuild;

    if (VersionInfo.FortniteVersion < 27)
        NewBuild = ReplaceBuildingActor(Building, 1, NewClass, Building->CurrentBuildingLevel, RotationIterations, bMirrored, PlayerController);
    else
        NewBuild = ReplaceBuildingActor__New(Building, 1, NewClass, Building->CurrentBuildingLevel, RotationIterations, bMirrored, PlayerController);

    /*else
    {
        // reimpl of replacebuildingactor
        NewBuild = ABuildingSMActor::K2_SpawnBuildingActor(PlayerController, NewClass, Building->GetTransform(), nullptr, nullptr, true, false);

        NewBuild->CurrentBuildingLevel = Building->CurrentBuildingLevel;
        NewBuild->SetMirrored(bMirrored);
        NewBuild->SetTeam(Building->TeamIndex);
        auto InitializeBuildingActor = (void(*)(ABuildingSMActor*,
            uint8 Reason,
            int16 InOwnerPersistentID,
            ABuildingSMActor * BuildingOwner,
            const ABuildingSMActor * ReplacedBuilding,
            bool bForcePlayBuildUpAnim)) InitializeBuildingActor_;
        InitializeBuildingActor(NewBuild, 2, ((AFortPlayerStateAthena*)PlayerController->PlayerState)->WorldPlayerId, nullptr, Building, true);
        NewBuild->BuildingReplacementType = 1;

        Building->ReplacementDestructionReason = 1;
        Building->OnReplacementDestruction.Process(1, NewBuild);
        Building->bAutoReleaseCurieContainerOnDestroyed = false;

        auto PostInitializeSpawnedBuildingActor = (void(*)(ABuildingSMActor*, uint8_t Reason)) PostInitializeSpawnedBuildingActor_;
        PostInitializeSpawnedBuildingActor(NewBuild, 2);
        UWorld::FinishSpawnActor(NewBuild, Building->K2_GetActorLocation(), Building->K2_GetActorRotation());
        Building->SilentDie(true);
    }*/

    if (NewBuild)
    {
        NewBuild->bPlayerPlaced = true;
    }
}

void AFortPlayerControllerAthena::ServerEndEditingBuildingActor(UObject* Context, FFrame& Stack)
{
    ABuildingSMActor* Building;
    Stack.StepCompiledIn(&Building);
    Stack.IncrementCode();

    auto PlayerController = (AFortPlayerControllerAthena*)Context;
    if (VersionInfo.FortniteVersion >= 33)
    {
        static int en = 0;
        if (en++ < 40)
            BORON_LOG("[Boron][Edit] end building=%p editor=%p self=%p destroyed=%d\n", (void*)Building, Building ? (void*)Building->EditingPlayer : nullptr,
                   PlayerController ? (void*)PlayerController->PlayerState : nullptr, Building ? (int)Building->bDestroyed : -1);
    }
    if (!PlayerController || !PlayerController->MyFortPawn || !Building || !Building->IsA<ABuildingSMActor>() ||
        Building->EditingPlayer != PlayerController->PlayerState /* || Building->Team != static_cast<AFortPlayerStateAthena*>(PlayerController->PlayerState)->TeamIndex*/
        || Building->bDestroyed)
        return;

    SetEditingPlayer(Building, nullptr);

    /*if (VersionInfo.EngineVersion >= 4.24)
    {
        auto EditToolEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry)
            {
                return entry.ItemDefinition->Class == UFortEditToolItemDefinition::StaticClass();
            }, FFortItemEntry::Size());

        PlayerController->MyFortPawn->EquipWeaponDefinition((UFortWeaponItemDefinition*)EditToolEntry->ItemDefinition, EditToolEntry->ItemGuid, EditToolEntry->HasTrackerGuid() ?
    EditToolEntry->TrackerGuid : FGuid(), false);
    }*/

    auto EditToolEntry =
        PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry) { return entry.ItemDefinition->Class == UFortEditToolItemDefinition::StaticClass(); }, FFortItemEntry::Size());

    if (!EditToolEntry)
        return;

    auto EditToolPtr = PlayerController->Pawn->CurrentWeaponList.Search([&](AActor* Weapon__Uncasted) { return ((AFortWeapon*)Weapon__Uncasted)->ItemEntryGuid == EditToolEntry->ItemGuid; });

    if (!EditToolPtr)
        return;

    if (auto EditTool = *(AFortWeap_EditingTool**)EditToolPtr)
    {
        EditTool->EditActor = nullptr;
        EditTool->ForceNetUpdate();
        EditTool->OnRep_EditActor();
    }
}

void AFortPlayerControllerAthena::ServerRepairBuildingActor(UObject* Context, FFrame& Stack)
{
    ABuildingSMActor* Building;
    Stack.StepCompiledIn(&Building);
    Stack.IncrementCode();
    auto PlayerController = (AFortPlayerControllerAthena*)Context;
    if (!PlayerController || !Building->IsA<ABuildingSMActor>())
        return;

    auto Price = (int32)std::floor((10.f * (1.f - Building->GetHealthPercent())) * 0.75f);
    auto res = UFortKismetLibrary::K2_GetResourceItemDefinition(Building->ResourceType);
    auto ItemP = PlayerController->WorldInventory->Inventory.ItemInstances.Search([res](UFortWorldItem* entry) { return entry->ItemEntry.ItemDefinition == res; });
    auto itemEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([res](FFortItemEntry& entry) { return entry.ItemDefinition == res; }, FFortItemEntry::Size());
    if (!ItemP)
        return;
    auto Item = *ItemP;
    if ((itemEntry->Count - Price) < 0)
        return;

    itemEntry->Count -= Price;
    if (itemEntry->Count <= 0)
        PlayerController->WorldInventory->Remove(itemEntry->ItemGuid);
    else
    {
        Item->ItemEntry.Count = itemEntry->Count;
        PlayerController->WorldInventory->UpdateEntry(*itemEntry);
        Item->ItemEntry.bIsDirty = true;
    }

    Building->RepairBuilding(PlayerController, Price);
}

void AFortPlayerControllerAthena::ServerAttemptInventoryDrop(UObject* Context, FFrame& Stack)
{
    FGuid Guid;
    int32 Count;
    bool bTrash = false; // this only exists on some newer builds
    Stack.StepCompiledIn(&Guid);
    Stack.StepCompiledIn(&Count);
    Stack.StepCompiledIn(&bTrash);
    Stack.IncrementCode();
    auto PlayerController = (AFortPlayerControllerAthena*)Context;

    if (!PlayerController || !PlayerController->Pawn)
        return;

    static bool bVtLogged = false;
    if (!bVtLogged && VersionInfo.FortniteVersion >= 33)
    {
        bVtLogged = true;
        auto Vt = *(uint64_t**)PlayerController;
        auto Base = Memcury::PE::GetModuleBase();
        BORON_LOG("[Boron][VT] dropImpl=0x%llx editValidate=0x%llx editImpl=0x%llx\n", Vt[0x11F0 / 8] - Base, Vt[0x12B0 / 8] - Base, Vt[0x12B8 / 8] - Base);
    }
    BORON_LOG("[Boron][Drop] count=%d trash=%d\n", Count, (int)bTrash);

    auto ItemP = PlayerController->WorldInventory->Inventory.ItemInstances.Search([&](UFortWorldItem* entry) { return entry->ItemEntry.ItemGuid == Guid; });
    auto itemEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry) { return entry.ItemGuid == Guid; }, FFortItemEntry::Size());
    if (!ItemP)
        return;
    auto Item = *ItemP;

    auto DropDef = Item->ItemEntry.ItemDefinition;
    if (!DropDef || DropDef->IsA<UFortWeaponMeleeItemDefinition>() || DropDef->IsA<UFortBuildingItemDefinition>() || DropDef->IsA<UFortEditToolItemDefinition>())
        return;

    if (!FFortItemEntry::HasCount())
    {

        int64* Stack = CH6StackSize(&Item->ItemEntry);
        int64* RepStack = itemEntry ? CH6StackSize(itemEntry) : nullptr;
        int Have = Stack ? (int)*Stack : 1;
        int Drop = (Count <= 0 || Count > Have) ? Have : Count;
        auto PawnLoc = PlayerController->Pawn->K2_GetActorLocation();
        auto TossLoc = PawnLoc + PlayerController->Pawn->GetActorForwardVector() * 450.f + FVector(0, 0, 50);
        auto DropWeap = PlayerController->MyFortPawn ? (AFortWeapon*)PlayerController->MyFortPawn->CurrentWeapon : nullptr;
        if (DropWeap && DropWeap->ItemEntryGuid == Guid && DropWeap->IsA(AFortWeaponRanged::StaticClass()) && ((AFortWeaponRanged*)DropWeap)->HasAmmoCount())
        {
            static UObject* DropLoadedCache = nullptr;
            auto Ammo = ((AFortWeaponRanged*)DropWeap)->AmmoCount;
            if (auto Saved = (int32*)CH6Component(&Item->ItemEntry, "FortItemComponentData_LoadedAmmo", &DropLoadedCache))
                *Saved = Ammo;
            if (Offsets::Is3400())
                Item->ItemEntry.LoadedAmmo = Ammo;
        }
        AFortInventory::SpawnPickup(PawnLoc, Item->ItemEntry, EFortPickupSourceTypeFlag::GetPlayer(), EFortPickupSpawnSource::GetUnset(), PlayerController->MyFortPawn, Drop, true, true, true, nullptr, TossLoc);
        if (Drop >= Have)
            PlayerController->WorldInventory->Remove(Guid);
        else
        {
            *Stack -= Drop;
            if (RepStack)
            {
                *RepStack = *Stack;
                PlayerController->WorldInventory->Inventory.MarkItemDirty(*itemEntry);
            }
            PlayerController->WorldInventory->bRequiresLocalUpdate = true;
            PlayerController->WorldInventory->HandleInventoryLocalUpdate();
        }
        return;
    }

    if (!itemEntry)
        return;

    itemEntry->Count -= Count;

    FVector FinalLoc = PlayerController->Pawn->K2_GetActorLocation();

    static auto WID_Launcher_Petrol = FindObject<UFortWorldItemDefinition>(L"/Game/Athena/Items/Weapons/Prototype/WID_Launcher_Petrol.WID_Launcher_Petrol");

    if (itemEntry->ItemDefinition == WID_Launcher_Petrol)
    {
        static auto BGA_Petrol_PickupClass = FindObject<UClass>(L"/Game/Athena/Items/Weapons/Prototype/PetrolPump/BGA_Petrol_Pickup.BGA_Petrol_Pickup_C");

        AActor* PetrolPickup = UWorld::SpawnActor<AActor>(BGA_Petrol_PickupClass, FinalLoc);

        PlayerController->WorldInventory->Remove(Guid);
        PlayerController->WorldInventory->Update(itemEntry);

        return;
    }

    FVector ForwardVector = PlayerController->Pawn->GetActorForwardVector();
    // ForwardVector.Z = 0.0f;
    // ForwardVector.Normalize();

    FinalLoc = FinalLoc + ForwardVector * 450.f;
    FinalLoc.Z += 50.f;

    const float RandomAngleVariation = ((float)rand() * 0.00109866634f) - 18.f;
    const float FinalAngle = (RandomAngleVariation + 360.f / ((float)rand() * 0.00015259254737998596f)) * 0.017453292519943295f;

    FinalLoc.X += cos(FinalAngle) * 100.f;
    FinalLoc.Y += sin(FinalAngle) * 100.f;

    AFortInventory::SpawnPickup(PlayerController->Pawn->K2_GetActorLocation() + PlayerController->Pawn->GetActorForwardVector() * 70.f + FVector(0, 0, 50), *itemEntry, EFortPickupSourceTypeFlag::GetPlayer(),
                                EFortPickupSpawnSource::GetUnset(), PlayerController->MyFortPawn, Count, true, true, true, nullptr, FinalLoc);
    if (itemEntry->Count <= 0 || Count < 0)
        PlayerController->WorldInventory->Remove(Guid);
    else
    {
        Item->ItemEntry.Count = itemEntry->Count;
        PlayerController->WorldInventory->UpdateEntry(*itemEntry);
        Item->ItemEntry.bIsDirty = true;
    }
}

class UAthenaToyItemDefinition : public UObject
{
public:
    UCLASS_COMMON_MEMBERS(UAthenaToyItemDefinition);

    DEFINE_PROP(ToySpawnAbility, TSoftClassPtr<UClass>);
};

extern uint64_t ConstructAbilitySpec;
uint64_t GiveAbilityAndActivateOnce;
void AFortPlayerControllerAthena::ServerPlayEmoteItem_(UObject* Context, FFrame& Stack)
{
    UObject* Asset;
    float RandomNumber = 0.f;
    Stack.StepCompiledIn(&Asset);
    Stack.StepCompiledIn(&RandomNumber);
    Stack.IncrementCode();
    auto PlayerController = (AFortPlayerControllerAthena*)Context;

    if (!PlayerController || !PlayerController->MyFortPawn || !Asset)
        return;

    auto AbilitySystemComponent = ((AFortPlayerStateAthena*)PlayerController->PlayerState)->AbilitySystemComponent;

    if (auto CharacterVehicle = PlayerController->Pawn->Cast<AFortCharacterVehicle>())
        AbilitySystemComponent = CharacterVehicle->OverrideAbilitySystemComponent;
    UObject* AbilityToUse = nullptr;

    static auto SprayClass = FindClass("AthenaSprayItemDefinition");
    if (Asset->IsA(SprayClass))
    {
        static auto SprayAbilityClass = FindObject<UClass>(L"/Game/Abilities/Sprays/GAB_Spray_Generic.GAB_Spray_Generic_C");
        AbilityToUse = SprayAbilityClass->GetDefaultObj();

        PlayerController->GetQuestManager(1)->SendStatEvent(PlayerController, EFortQuestObjectiveStatEvent::GetSpray(), 1, true, nullptr);
    }
    else if (auto ToyAsset = Asset->Cast<UAthenaToyItemDefinition>())
    {
        AbilityToUse = ToyAsset->ToySpawnAbility->GetDefaultObj();

        PlayerController->GetQuestManager(1)->SendStatEvent(PlayerController, EFortQuestObjectiveStatEvent::GetToy(), 1, true, nullptr);
    }
    else if (auto DanceAsset = Asset->Cast<UAthenaDanceItemDefinition>())
    {
        static auto HasbMovingEmote = PlayerController->MyFortPawn->HasbMovingEmote();
        if (HasbMovingEmote)
            PlayerController->MyFortPawn->bMovingEmote = DanceAsset->bMovingEmote;

        static auto HasWalkForwardSpeed = PlayerController->MyFortPawn->HasEmoteWalkSpeed();
        if (HasWalkForwardSpeed)
            PlayerController->MyFortPawn->EmoteWalkSpeed = DanceAsset->WalkForwardSpeed;

        static auto HasbMovingEmoteForwardOnly = PlayerController->MyFortPawn->HasbMovingEmoteForwardOnly();
        if (HasbMovingEmoteForwardOnly)
            PlayerController->MyFortPawn->bMovingEmoteForwardOnly = DanceAsset->bMoveForwardOnly;

        static auto HasbMovingEmoteFollowingOnly = PlayerController->MyFortPawn->HasbMovingEmoteFollowingOnly();
        if (HasbMovingEmoteFollowingOnly)
            PlayerController->MyFortPawn->bMovingEmoteFollowingOnly = DanceAsset->bMoveFollowingOnly;

        auto CustomAbility = DanceAsset->HasCustomDanceAbility() ? DanceAsset->CustomDanceAbility.Get() : nullptr;

        if (CustomAbility)
            AbilityToUse = CustomAbility->GetDefaultObj();
        else
        {
            static auto EmoteAbilityClass = FindObject<UClass>(L"/Game/Abilities/Emotes/GAB_Emote_Generic.GAB_Emote_Generic_C");
            AbilityToUse = EmoteAbilityClass->GetDefaultObj();
        }

        PlayerController->GetQuestManager(1)->SendStatEvent(PlayerController, EFortQuestObjectiveStatEvent::GetEmote(), 1, true, nullptr);
    }

    static int EmoteDiag = 0;
    if (VersionInfo.FortniteVersion >= 32 && EmoteDiag++ < 10)
        BORON_LOG("[Boron][Emote] asset=%s ability=%p give=%p ctor=%p asc=%p\n", Asset->Name.ToString().c_str(), AbilityToUse, (void*)GiveAbilityAndActivateOnce, (void*)ConstructAbilitySpec, AbilitySystemComponent);

    if (AbilityToUse && GiveAbilityAndActivateOnce && AbilitySystemComponent)
    {
        auto Spec = (FGameplayAbilitySpec*)malloc(FGameplayAbilitySpec::Size());
        memset(PBYTE(Spec), 0, FGameplayAbilitySpec::Size());

        if (ConstructAbilitySpec)
            ((void (*)(FGameplayAbilitySpec*, const UObject*, int, int, UObject*))ConstructAbilitySpec)(Spec, AbilityToUse, 1, -1, Asset);
        else
        {
            Spec->MostRecentArrayReplicationKey = -1;
            Spec->ReplicationID = -1;
            Spec->ReplicationKey = -1;
            Spec->Ability = (UFortGameplayAbility*)AbilityToUse;
            Spec->Level = 1;
            Spec->InputID = -1;
            Spec->Handle.Handle = rand();
            Spec->SourceObject = Asset;
        }
        FGameplayAbilitySpecHandle handle;
        ((void (*)(UAbilitySystemComponent*, FGameplayAbilitySpecHandle*, FGameplayAbilitySpec*, void*))GiveAbilityAndActivateOnce)(AbilitySystemComponent, &handle, Spec, nullptr);

        free(Spec);

        if (PlayerController->MyFortPawn->HasLastReplicatedEmoteExecuted())
        {
            auto OldEmote = PlayerController->MyFortPawn->LastReplicatedEmoteExecuted;
            PlayerController->MyFortPawn->LastReplicatedEmoteExecuted = Asset;
            PlayerController->MyFortPawn->OnRep_LastReplicatedEmoteExecuted(OldEmote);
        }
    }
}

uint8 ToDeathCause(AFortPlayerPawnAthena* Pawn, FGameplayTagContainer& DeathTags, bool bDBNO)
{
    static auto ToDeathCause = AFortPlayerStateAthena::GetDefaultObj()->GetFunction("ToDeathCause");
    if (ToDeathCause)
    {
        if (!AFortPlayerStateAthena::ToDeathCause__Ptr)
            AFortPlayerStateAthena::ToDeathCause__Ptr = ToDeathCause;

        return AFortPlayerStateAthena::ToDeathCause(DeathTags, bDBNO);
    }
    else if (VersionInfo.EngineVersion >= 4.19)
    {
        static uint64_t ToDeathCauseNative = 0;

        if (!ToDeathCauseNative)
        {
            if (VersionInfo.EngineVersion == 4.19)
                ToDeathCauseNative = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 48 83 EC 20 41 0F B6 F8 48 8B DA 48 8B F1 E8 ? ? ? ? 33 ED").Get();
            else if (VersionInfo.EngineVersion == 4.20)
                ToDeathCauseNative = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 20 0F B6 FA 48 8B D9 E8 ? ? ? ? 33 F6 48 89 74 24").Get();
            else if (VersionInfo.EngineVersion == 4.21)
                ToDeathCauseNative = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC 20 0F B6 FA 48 8B D9 E8 ? ? ? ? 33").Get();
        }

        if (ToDeathCauseNative)
        {
            if (VersionInfo.EngineVersion == 4.19)
            {
                static uint8 (*ToDeathCause_)(AFortPlayerPawnAthena* Pawn, FGameplayTagContainer TagContainer, char bDBNO) = decltype(ToDeathCause_)(ToDeathCauseNative);
                return ToDeathCause_(Pawn, DeathTags, bDBNO);
            }
            else
            {
                static uint8 (*ToDeathCause_)(FGameplayTagContainer TagContainer, char bDBNO) = decltype(ToDeathCause_)(ToDeathCauseNative);
                return ToDeathCause_(DeathTags, bDBNO);
            }
        }
    }

    return 0;
}

uint64 RemoveFromAlivePlayers_ = 0;
void AFortPlayerControllerAthena::ClientOnPawnDied(AFortPlayerControllerAthena* PlayerController, FFortPlayerDeathReport& DeathReport)
{
    if (!PlayerController)
        return ClientOnPawnDiedOG(PlayerController, DeathReport);
    auto GameMode = (AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode;
    auto GameState = (AFortGameStateAthena*)GameMode->GameState;
    auto PlayerState = (AFortPlayerStateAthena*)PlayerController->PlayerState;

    if (!FFortItemEntry::HasCount())
    {
        int dropped = 0;
        if (PlayerController->WorldInventory && PlayerController->Pawn && !GameRuleConfig::bKeepInventory)
        {
            auto DeathLoc = PlayerController->Pawn->K2_GetActorLocation();
            for (int i = 0; i < PlayerController->WorldInventory->Inventory.ReplicatedEntries.Num(); i++)
            {
                auto& entry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Get(i, FFortItemEntry::Size());
                if (!entry.ItemDefinition || !entry.ItemDefinition->CanBeDropped())
                    continue;
                auto Loc = DeathLoc + FVector((float)((rand() % 160) - 80), (float)((rand() % 160) - 80), 50.f);
                AFortInventory::SpawnPickup(Loc, entry, EFortPickupSourceTypeFlag::GetPlayer(), EFortPickupSpawnSource::GetPlayerElimination(), PlayerController->MyFortPawn);
                dropped++;
            }
        }
        static int dlog = 0;
        if (dlog++ < 20)
            BORON_LOG("[Boron][Death] CH6 pawn died pawn=%p loc.z=%.0f dropped=%d\n", (void*)PlayerController->Pawn,
                   PlayerController->Pawn ? PlayerController->Pawn->K2_GetActorLocation().Z : 0.0, dropped);
    }
    else if (PlayerController->WorldInventory && PlayerController->Pawn &&
        ((PlayerController->Pawn->HasbShouldDropItemsOnDeath() ? PlayerController->Pawn->bShouldDropItemsOnDeath : true) && !GameRuleConfig::bKeepInventory))
    {
        bool bHasMats = false;
        for (int i = 0; i < PlayerController->WorldInventory->Inventory.ReplicatedEntries.Num(); i++)
        {
            auto& entry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Get(i, FFortItemEntry::Size());

            if (entry.ItemDefinition->CanBeDropped())
                AFortInventory::SpawnPickup(PlayerController->Pawn->K2_GetActorLocation(), entry, EFortPickupSourceTypeFlag::GetPlayer(), EFortPickupSpawnSource::GetPlayerElimination(),
                                            PlayerController->MyFortPawn);
        }
    }

    auto KillerPlayerState = (AFortPlayerStateAthena*)DeathReport.KillerPlayerState;
    auto KillerPawn = (AFortPlayerPawnAthena*)DeathReport.KillerPawn;
    auto KillerPlayerController = KillerPlayerState ? (AFortPlayerControllerAthena*)KillerPlayerState->Owner : nullptr;

    if (VersionInfo.FortniteVersion > 1.8 || VersionInfo.EngineVersion >= 4.19)
    {
        if (PlayerState->HasPawnDeathLocation())
            PlayerState->PawnDeathLocation = PlayerController->Pawn ? PlayerController->Pawn->K2_GetActorLocation() : FVector();

        if (PlayerState->HasDeathInfo())
        {
            memset(&PlayerState->DeathInfo, 0, FDeathInfo::Size());
            PlayerState->DeathInfo.bDBNO = PlayerController->Pawn ? PlayerController->Pawn->IsDBNO() : false;
            if (FDeathInfo::HasKiller())
                PlayerState->DeathInfo.Killer = KillerPlayerState;
            if (FDeathInfo::HasDeathLocation())
                PlayerState->DeathInfo.DeathLocation = PlayerState->HasPawnDeathLocation() ? PlayerState->PawnDeathLocation : (PlayerController->Pawn ? PlayerController->Pawn->K2_GetActorLocation() : FVector());
            if (FDeathInfo::HasDeathTags())
                PlayerState->DeathInfo.DeathTags =
                    /*DeathReport.Tags*/ PlayerController->Pawn
                        ? *(FGameplayTagContainer*)(__int64(&PlayerController->Pawn->MoveSoundStimulusBroadcastInterval) + (VersionInfo.FortniteVersion >= 11 && VersionInfo.FortniteVersion < 18 ? 0x18 : 0x10))
                        : FGameplayTagContainer();
            if (FDeathInfo::HasDeathClassSlot())
                PlayerState->DeathInfo.DeathClassSlot = -1;
            PlayerState->DeathInfo.DeathCause = ToDeathCause(PlayerController->Pawn, DeathReport.Tags, PlayerState->DeathInfo.bDBNO);
            // PlayerState->DeathInfo.Downer = KillerPlayerState;
            if (FDeathInfo::HasFinisherOrDowner())
                PlayerState->DeathInfo.FinisherOrDowner = KillerPlayerState ? KillerPlayerState : PlayerState;
            if (FDeathInfo::HasFinisherOrDownerTags())
                PlayerState->DeathInfo.FinisherOrDownerTags = KillerPawn ? KillerPawn->GameplayTags : PlayerController->Pawn->GameplayTags;
            if (FDeathInfo::HasVictimTags())
                PlayerState->DeathInfo.VictimTags = PlayerController->Pawn->GameplayTags;
            if (FDeathInfo::HasDistance())
                PlayerState->DeathInfo.Distance = PlayerController->Pawn ? (PlayerState->DeathInfo.DeathCause != /*EDeathCause::FallDamage*/ 1
                                                                                ? (KillerPawn ? KillerPawn->GetDistanceTo(PlayerController->Pawn) : 0)
                                                                                : (PlayerController->MyFortPawn->HasLastFallDistance() ? PlayerController->MyFortPawn->LastFallDistance : 0))
                                                                         : 0;
            if (FDeathInfo::HasbInitialized())
                PlayerState->DeathInfo.bInitialized = true;
            PlayerState->OnRep_DeathInfo();
        }

        {
            static int kn = 0;
            if (kn++ < 30)
                BORON_LOG("[Boron][Elim] victim=%p victimBot=%d killerPS=%p killerPawn=%p killerCtrl=%p counted=%d\n", (void*)PlayerController, PlayerState && PlayerState->HasbIsABot() ? (int)PlayerState->bIsABot : -1,
                             (void*)KillerPlayerState, (void*)KillerPawn, KillerPawn ? (void*)KillerPawn->Controller : nullptr,
                             (int)(KillerPlayerState && KillerPawn && KillerPawn->Controller && KillerPawn->Controller != PlayerController));
        }
        if (KillerPlayerState && KillerPawn && KillerPawn->Controller && KillerPawn->Controller != PlayerController)
        {
            if (KillerPlayerState->HasKillScore())
                KillerPlayerState->KillScore++;
            else
                KillerPlayerState->Kills++;
            KillerPlayerState->OnRep_Kills();
            if (KillerPlayerState->HasTeamKillScore())
            {
                KillerPlayerState->TeamKillScore++;
                KillerPlayerState->OnRep_TeamKillScore();
            }

            struct Test
            {
                AFortPlayerStateAthena* ps;
                uint8_t p[0x8];
            };

            Test t{ PlayerState };
            KillerPlayerState->ClientReportKill(t);
            if (KillerPlayerState->HasTeamKillScore())
                KillerPlayerState->ClientReportTeamKill(KillerPlayerState->TeamKillScore);

            for (auto& Damager : PlayerController->Pawn->Damagers)
            {
                if (Damager.DamageCauser != KillerPlayerController && Damager.DamageCauser->IsA<AFortPlayerControllerAthena>())
                {
                    FGameplayTagContainer TargetTags{};
                    auto DamagerController = (AFortPlayerControllerAthena*)Damager.DamageCauser;

                    auto Interface = (IGameplayTagAssetInterface*)PlayerController->Pawn->GetInterface(IGameplayTagAssetInterface::StaticClass());
                    if (Interface)
                    {
                        auto GetOwnedGameplayTags = (void (*)(IGameplayTagAssetInterface*, FGameplayTagContainer*))Interface->Vft[0x2];
                        GetOwnedGameplayTags(Interface, &TargetTags);
                        // Interface->GetOwnedGameplayTags(&TargetTags);
                    }

                    DamagerController->GetQuestManager(1)->SendStatEvent(DamagerController, EFortQuestObjectiveStatEvent::GetKillContribution(), 1, false, PlayerController->Pawn, TargetTags);

                    TargetTags.GameplayTags.Free();
                    TargetTags.ParentTags.Free();
                }
            }

            FGameplayTagContainer TargetTags{};

            auto Interface = (IGameplayTagAssetInterface*)PlayerController->Pawn->GetInterface(IGameplayTagAssetInterface::StaticClass());
            if (Interface)
            {
                auto GetOwnedGameplayTags = (void (*)(IGameplayTagAssetInterface*, FGameplayTagContainer*))Interface->Vft[0x2];
                GetOwnedGameplayTags(Interface, &TargetTags);
                // Interface->GetOwnedGameplayTags(&TargetTags);
            }

            KillerPlayerController->GetQuestManager(1)->SendStatEvent(KillerPlayerController, EFortQuestObjectiveStatEvent::GetKill(), 1, false, PlayerController->Pawn, TargetTags);

            TargetTags.GameplayTags.Free();
            TargetTags.ParentTags.Free();
        }

        static auto IsRespawningAllowedFunc = GameState->GetFunction("IsRespawningAllowed");

        bool bRespawnAllowed = false;

        if (!IsRespawningAllowedFunc)
        {
            auto Playlist = VersionInfo.FortniteVersion >= 3.5 && GameMode->HasWarmupRequiredPlayerCount()
                                ? (GameMode->GameState->HasCurrentPlaylistInfo() ? GameMode->GameState->CurrentPlaylistInfo.BasePlaylist : GameMode->GameState->CurrentPlaylistData)
                                : nullptr;

            // respawn except storm needs to be fixed
            bRespawnAllowed = Playlist ? Playlist->RespawnType > 0 : false;
        }
        else
            bRespawnAllowed = GameState->Call<bool>(IsRespawningAllowedFunc, PlayerState);

        if (!bRespawnAllowed && (PlayerController->Pawn ? !PlayerController->Pawn->IsDBNO() : true) && PlayerState->HasPlace())
        {
            PlayerState->Place = GameState->PlayersLeft;
            PlayerState->OnRep_Place();

            AFortWeapon* DamageCauser = nullptr;
            static auto ProjectileBaseClass = FindClass("FortProjectileBase");
            if (DeathReport.DamageCauser ? DeathReport.DamageCauser->IsA(ProjectileBaseClass) : false)
            {
                auto Owner = DeathReport.DamageCauser->Owner;

                if (Owner->Cast<AFortWeapon>())
                    DamageCauser = (AFortWeapon*)Owner;
                else if (auto Controller = Owner->Cast<AFortPlayerControllerAthena>())
                    DamageCauser = (AFortWeapon*)Controller->Pawn->CurrentWeapon;
                else if (auto Pawn = Owner->Cast<AFortPlayerPawnAthena>())
                    DamageCauser = (AFortWeapon*)Pawn->CurrentWeapon;
            }
            else if (auto Weapon = DeathReport.DamageCauser ? DeathReport.DamageCauser->Cast<AFortWeapon>() : nullptr)
                DamageCauser = Weapon;
            if (Offsets::Is3400())
                BORON_LOG("[Boron][Death] RemoveFromAlivePlayers=%d playersLeft before=%d\n", (int)(RemoveFromAlivePlayers_ != 0), (int)GameState->PlayersLeft);

            if (RemoveFromAlivePlayers_)
            {
                ((void (*)(AFortGameMode*, AFortPlayerControllerAthena*, AFortPlayerStateAthena*, AFortPlayerPawnAthena*, UFortItemDefinition*, uint8, char))RemoveFromAlivePlayers_)(
                    GameMode, PlayerController, KillerPlayerState == PlayerState ? nullptr : KillerPlayerState, KillerPawn, DamageCauser->IsA<AFortWeapon>() ? DamageCauser->WeaponData : nullptr,
                    PlayerState->HasDeathInfo() ? PlayerState->DeathInfo.DeathCause : 0, 0);
            }

            AFortGameMode::ArenaPlayersLeftChanged(GameMode, GameState->PlayersLeft);
            RecordVictoryCrownResult(PlayerController, false, false);

            if (VersionInfo.FortniteVersion >= 15)
            {
                // static auto SpectatingName = FName(L"Spectating");
                // PlayerController->StateName = SpectatingName;
                // PlayerController->ClientGotoState(SpectatingName);
                PlayerController->Pawn->CharacterMovement->ProcessEvent(PlayerController->Pawn->CharacterMovement->GetFunction("DisableMovement"), nullptr);
            }

            if (PlayerController->Pawn && KillerPlayerState && KillerPlayerState != PlayerState && KillerPlayerState->Place == 1)
            {
                /*if (PlayerState->Place == 1)
                {
                    KillerPlayerState = PlayerState;
                    KillerPawn = (AFortPlayerPawnAthena*)PlayerController->Pawn;
                }*/

                auto KillerWeapon = DamageCauser ? DamageCauser->WeaponData : nullptr;

                if (VersionInfo.FortniteVersion >= 16)
                    KillerPlayerController->PlayWinEffects(KillerPawn, KillerWeapon, PlayerState->DeathInfo.DeathCause, false);
                KillerPlayerController->ClientNotifyWon(KillerPawn, KillerWeapon, PlayerState->DeathInfo.DeathCause);
                KillerPlayerController->ClientNotifyTeamWon(KillerPawn, KillerWeapon, PlayerState->DeathInfo.DeathCause);

                bool bKillerWasCrowned = HasVictoryCrownSafe(KillerPlayerController);
                if (KillerPlayerState != PlayerState && VersionInfo.FortniteVersion >= 19)
                {
                    auto Crown = FindObject<UFortItemDefinition>(L"/VictoryCrownsGameplay/Items/AGID_VictoryCrown.AGID_VictoryCrown");

                    TArray<FFortItemEntryStateValue> StateValues{};
                    auto Value = (FFortItemEntryStateValue*)malloc(FFortItemEntryStateValue::Size());
                    memset((PBYTE)Value, 0, FFortItemEntryStateValue::Size());

                    Value->IntValue = 1;
                    Value->StateType = 2;
                    StateValues.Add(*Value, FFortItemEntryStateValue::Size());

                    free(Value);
                    KillerPlayerController->WorldInventory->GiveItem(Crown, 1, 0, 0, true, true, 0, StateValues);
                    StateValues.Free();
                }

                GameState->WinningTeam = KillerPlayerState->TeamIndex;
                GameState->OnRep_WinningTeam();
                if (GameState->HasWinningPlayerState())
                {
                    GameState->WinningPlayerState = KillerPlayerState;
                    GameState->OnRep_WinningPlayerState();
                }

                RecordVictoryCrownResult(KillerPlayerController, true, bKillerWasCrowned);
            }
        }

        if (GameRuleConfig::SiphonAmount > 0 && PlayerController->Pawn && KillerPlayerState && KillerPlayerState->AbilitySystemComponent && KillerPawn && KillerPawn->Controller != PlayerController)
        {
            auto Handle = KillerPlayerState->AbilitySystemComponent->MakeEffectContext();
            FGameplayTag Tag;
            static auto Cue = FName(L"GameplayCue.Shield.PotionConsumed");
            Tag.TagName = Cue;
            auto PredictionKey = (FPredictionKey*)malloc(FPredictionKey::Size());
            memset((PBYTE)PredictionKey, 0, FPredictionKey::Size());
            KillerPlayerState->AbilitySystemComponent->NetMulticast_InvokeGameplayCueAdded(Tag, *PredictionKey, Handle);
            KillerPlayerState->AbilitySystemComponent->NetMulticast_InvokeGameplayCueExecuted(Tag, *PredictionKey, Handle);
            free(PredictionKey);

            auto Health = KillerPawn->GetHealth();
            auto Shield = KillerPawn->GetShield();

            if (Health == 100)
            {
                Shield += Shield + GameRuleConfig::SiphonAmount;
            }
            else if (Health + GameRuleConfig::SiphonAmount > 100)
            {
                Health = 100;
                Shield += (Health + GameRuleConfig::SiphonAmount) - 100;
            }
            else if (Health + GameRuleConfig::SiphonAmount <= 100)
            {
                Health += GameRuleConfig::SiphonAmount;
            }

            KillerPawn->SetHealth(Health);
            KillerPawn->SetShield(Shield);
            // forgot to add this back
        }

        if (VersionInfo.FortniteVersion < 6)
        {
            if (GameState->GamePhase > 2)
            {
                if (GameMode->bAllowSpectateAfterDeath)
                {
                    PlayerController->PlayerToSpectateOnDeath =
                        KillerPawn ? KillerPawn : (GameMode->AlivePlayers.Num() > 0 ? ((AFortPlayerControllerAthena*)GameMode->AlivePlayers[rand() % GameMode->AlivePlayers.Num()])->Pawn : nullptr);

                    UKismetSystemLibrary::K2_SetTimer(PlayerController, FString(L"SpectateOnDeath"), 2.f, false);
                }
            }
        }
    }

    return ClientOnPawnDiedOG(PlayerController, DeathReport);
}

void AFortPlayerControllerAthena::ServerClientIsReadyToRespawn(UObject* Context, FFrame& Stack)
{
    Stack.IncrementCode();

    auto PlayerController = (AFortPlayerControllerAthena*)Context;

    auto GameMode = (AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode;
    auto GameState = (AFortGameStateAthena*)GameMode->GameState;
    auto PlayerState = (AFortPlayerStateAthena*)PlayerController->PlayerState;

    if (PlayerState->RespawnData.bRespawnDataAvailable && PlayerState->RespawnData.bServerIsReady)
    {
        auto RespawnData = PlayerState->RespawnData;
        FTransform SpawnTransform{};

        FQuat Rotation = PlayerState->RespawnData.RespawnRotation;
        SpawnTransform.Translation = PlayerState->RespawnData.RespawnLocation;
        SpawnTransform.Rotation = Rotation;

        auto Scale = FVector(1, 1, 1);
        SpawnTransform.Scale3D = Scale;

        auto NewPawn = GameMode->SpawnDefaultPawnAtTransform(PlayerController, SpawnTransform);
        PlayerController->Possess(NewPawn);
        PlayerController->RespawnPlayerAfterDeath(true);

        NewPawn->SetHealth(100.f);
        NewPawn->SetShield(0.f);

        if (VersionInfo.FortniteVersion >= 33 && NewPawn)
        {
            float OldTrace = GameState->HasDefaultParachuteDeployTraceForGroundDistance() ? GameState->DefaultParachuteDeployTraceForGroundDistance : -1.f;
            if (GameState->HasDefaultParachuteDeployTraceForGroundDistance() && GameState->DefaultParachuteDeployTraceForGroundDistance <= 0.f)
                GameState->DefaultParachuteDeployTraceForGroundDistance = 10000.f;
            bool bWasSkydiving = NewPawn->HasbIsSkydiving() ? (bool)NewPawn->bIsSkydiving : false;
            if (!bWasSkydiving)
                NewPawn->BeginSkydiving(false);
            NewPawn->BP_ForceOpenParachute();
            NewPawn->ForceNetUpdate();
            BORON_LOG("[Boron][Respawn] pawn=%p z=%.0f skydiving %d -> %d trace %.0f -> %.0f\n", (void*)NewPawn, (double)RespawnData.RespawnLocation.Z, (int)bWasSkydiving,
                   NewPawn->HasbIsSkydiving() ? (int)NewPawn->bIsSkydiving : -1, OldTrace,
                   GameState->HasDefaultParachuteDeployTraceForGroundDistance() ? GameState->DefaultParachuteDeployTraceForGroundDistance : -1.f);
        }

        auto Interface = PlayerController->PlayerState->GetInterface(IFortAbilitySystemInterface::StaticClass());
        if (InitializePlayerGameplayAbilities_ && Interface)
        {
            auto InitializePlayerGameplayAbilities = (void (*&)(const IInterface*))InitializePlayerGameplayAbilities_;

            InitializePlayerGameplayAbilities(Interface);
        }
        else
            for (auto& AbilitySet : AFortGameMode::AbilitySets)
                PlayerController->PlayerState->AbilitySystemComponent->GiveAbilitySet(AbilitySet);
    }

    PlayerState->RespawnData.bClientIsReady = true;
}

struct FCustomCharacterParts
{
public:
    USCRIPTSTRUCT_COMMON_MEMBERS(FCustomCharacterParts);
};

void AFortPlayerControllerAthena::InternalPickup(FFortItemEntry* PickupEntry)
{
    if (!PickupEntry || !PickupEntry->ItemDefinition)
        return;

    auto MaxStack = (int32)PickupEntry->ItemDefinition->GetMaxStackSize();
    int ItemCount = 0;

    if (!PickupEntry->ItemDefinition->HasbForceIntoOverflow() || !PickupEntry->ItemDefinition->bForceIntoOverflow)
        for (int i = 0; i < WorldInventory->Inventory.ReplicatedEntries.Num(); i++)
        {
            auto& Item = WorldInventory->Inventory.ReplicatedEntries.Get(i, FFortItemEntry::Size());

            if (AFortInventory::IsPrimaryQuickbar(Item.ItemDefinition) && (!Item.ItemDefinition->HasbForceIntoOverflow() || !Item.ItemDefinition->bForceIntoOverflow))
                ItemCount += Item.ItemDefinition->HasNumberOfSlotsToTake() ? Item.ItemDefinition->NumberOfSlotsToTake : 1;
        }

    // printf("br: %d\n", ItemCount);
    FVector FinalLoc = Pawn ? Pawn->K2_GetActorLocation() : FVector();

    FVector ForwardVector = Pawn ? Pawn->GetActorForwardVector() : FVector();
    ForwardVector.Z = 0.0f;
    ForwardVector.Normalize();

    FinalLoc = FinalLoc + ForwardVector * 450.f;
    FinalLoc.Z += 50.f;

    const float RandomAngleVariation = ((float)rand() * 0.00109866634f) - 18.f;
    const float FinalAngle = RandomAngleVariation * 0.017453292519943295f;

    FinalLoc.X += cos(FinalAngle) * 100.f;
    FinalLoc.Y += sin(FinalAngle) * 100.f;

    auto _SendStat = [&](int Count)
    {
        FGameplayTagContainer TargetTags{};

        auto Interface = (IGameplayTagAssetInterface*)PickupEntry->ItemDefinition->GetInterface(IGameplayTagAssetInterface::StaticClass());
        if (Interface)
        {
            auto GetOwnedGameplayTags = (void (*)(IGameplayTagAssetInterface*, FGameplayTagContainer*))Interface->Vft[0x2];
            GetOwnedGameplayTags(Interface, &TargetTags);
            // Interface->GetOwnedGameplayTags(&TargetTags);
        }

        GetQuestManager(1)->SendStatEvent(this, EFortQuestObjectiveStatEvent::GetCollect(), Count, true, (UObject*)PickupEntry->ItemDefinition, TargetTags);

        TargetTags.GameplayTags.Free();
        TargetTags.ParentTags.Free();
    };

    auto GiveOrSwap = [&]()
    {
        if (ItemCount >= 5 && AFortInventory::IsPrimaryQuickbar(PickupEntry->ItemDefinition))
        {
            if (!MyFortPawn || !MyFortPawn->CurrentWeapon)
                return;

            if (AFortInventory::IsPrimaryQuickbar(((AFortWeapon*)MyFortPawn->CurrentWeapon)->WeaponData))
            {
                auto itemEntry =
                    WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry) { return entry.ItemGuid == ((AFortWeapon*)MyFortPawn->CurrentWeapon)->ItemEntryGuid; }, FFortItemEntry::Size());

                AFortInventory::SpawnPickup(Pawn->K2_GetActorLocation() + Pawn->GetActorForwardVector() * 70.f + FVector(0, 0, 50), *itemEntry, EFortPickupSourceTypeFlag::GetPlayer(),
                                            EFortPickupSpawnSource::GetUnset(), MyFortPawn, -1, true, true, true, nullptr, FinalLoc);
                WorldInventory->Remove(((AFortWeapon*)MyFortPawn->CurrentWeapon)->ItemEntryGuid);
                auto Item = WorldInventory->GiveItem(*PickupEntry, PickupEntry->Count, true);
                ServerExecuteInventoryItem(Item->ItemEntry.ItemGuid);
                if (VersionInfo.FortniteVersion < 3)
                {
                    auto& QuickBar = (AFortInventory::IsPrimaryQuickbar(Item->ItemEntry.ItemDefinition) || Item->ItemEntry.ItemDefinition->ItemType == EFortItemType::GetWeaponHarvest())
                                         ? QuickBars->PrimaryQuickBar
                                         : QuickBars->SecondaryQuickBar;
                    int i = 0;
                    for (i = 0; i < QuickBar.Slots.Num(); i++)
                    {
                        auto& Slot = QuickBar.Slots.Get(i, FQuickBarSlot::Size());

                        for (auto& SlotItem : Slot.Items)
                            if (SlotItem == Item->ItemEntry.ItemGuid)
                            {
                                QuickBars->ServerActivateSlotInternal(
                                    !(AFortInventory::IsPrimaryQuickbar(Item->ItemEntry.ItemDefinition) || Item->ItemEntry.ItemDefinition->ItemType == EFortItemType::GetWeaponHarvest()), i, 0.f, true);
                                break;
                            }
                    }
                }
                else
                    ClientEquipItem(Item->ItemEntry.ItemGuid, true);
            }
            else
            {
                AFortInventory::SpawnPickup(Pawn->K2_GetActorLocation() + Pawn->GetActorForwardVector() * 70.f + FVector(0, 0, 50), *PickupEntry, EFortPickupSourceTypeFlag::GetPlayer(),
                                            EFortPickupSpawnSource::GetUnset(), MyFortPawn, -1, true, true, true, nullptr, FinalLoc);
                return;
            }
        }
        else
            WorldInventory->GiveItem(*PickupEntry, PickupEntry->Count, true);

        _SendStat(PickupEntry->Count);
    };

    auto GiveOrSwapStack = [&](int32 OriginalCount)
    {
        if (PickupEntry->ItemDefinition->bAllowMultipleStacks && ItemCount < 5)
        {
            WorldInventory->GiveItem(*PickupEntry, OriginalCount - MaxStack, true);
            _SendStat(PickupEntry->Count);
        }
        else
            AFortInventory::SpawnPickup(Pawn->K2_GetActorLocation() + Pawn->GetActorForwardVector() * 70.f + FVector(0, 0, 50), *PickupEntry, EFortPickupSourceTypeFlag::GetPlayer(),
                                        EFortPickupSpawnSource::GetUnset(), MyFortPawn, OriginalCount - MaxStack, true, true, true, nullptr, FinalLoc);
    };

    if (MaxStack > 1)
    {
        auto item = WorldInventory->Inventory.ItemInstances.Search([PickupEntry, MaxStack](UFortWorldItem* entry)
        { return entry->ItemEntry.ItemDefinition == PickupEntry->ItemDefinition && entry->ItemEntry.Count < MaxStack; });
        auto itemEntry = WorldInventory->Inventory.ReplicatedEntries.Search([PickupEntry, MaxStack](FFortItemEntry& entry) { return entry.ItemDefinition == PickupEntry->ItemDefinition && entry.Count < MaxStack; },
                                                                            FFortItemEntry::Size());

        if (item && *item && itemEntry)
        {
            bool bFound = false;
            /*for (int i = 0; i < itemEntry->StateValues.Num(); i++)
            {
                auto& StateValue = itemEntry->StateValues.Get(i, FFortItemEntryStateValue::Size());

                if (StateValue.StateType != 2)
                    continue;

                bFound = true;
                StateValue.IntValue = 0;
                break;
            }*/

            auto TheRealOriginalCount = itemEntry->Count;
            if ((itemEntry->Count += PickupEntry->Count) > MaxStack)
            {
                auto OriginalCount = itemEntry->Count;
                itemEntry->Count = MaxStack;

                GiveOrSwapStack(OriginalCount);
            }

            // full proper
            for (int i = 0; FFortItemEntry::HasStateValues() && i < itemEntry->StateValues.Num(); i++)
            {
                auto& StateValue = itemEntry->StateValues.Get(i, FFortItemEntryStateValue::Size());

                if (StateValue.StateType != 2)
                    continue;

                StateValue.IntValue = 1;
                bFound = true;
                break;
            }

            if (!bFound && FFortItemEntry::HasStateValues())
            {
                auto Value = (FFortItemEntryStateValue*)malloc(FFortItemEntryStateValue::Size());
                memset((PBYTE)Value, 0, FFortItemEntryStateValue::Size());

                Value->IntValue = 1;
                Value->StateType = 2;
                itemEntry->StateValues.Add(*Value, FFortItemEntryStateValue::Size());

                free(Value);
            }

            auto Gained = itemEntry->Count - TheRealOriginalCount;

            _SendStat(Gained);
            (*item)->ItemEntry.Count = itemEntry->Count;
            WorldInventory->UpdateEntry(*itemEntry);
        }
        else
        {
            auto itemEntry2 = WorldInventory->Inventory.ReplicatedEntries.Search([PickupEntry, MaxStack](FFortItemEntry& entry)
            { return entry.ItemDefinition == PickupEntry->ItemDefinition && entry.Count >= MaxStack; }, FFortItemEntry::Size());

            if (!itemEntry && itemEntry2 && !PickupEntry->ItemDefinition->bAllowMultipleStacks)
            {
                AFortInventory::SpawnPickup(Pawn->K2_GetActorLocation() + Pawn->GetActorForwardVector() * 70.f + FVector(0, 0, 50), *PickupEntry, EFortPickupSourceTypeFlag::GetPlayer(),
                                            EFortPickupSpawnSource::GetUnset(), MyFortPawn, PickupEntry->Count, true, true, true, nullptr, FinalLoc);
                return;
            }

            if (PickupEntry->Count > MaxStack)
            {
                auto OriginalCount = PickupEntry->Count;
                PickupEntry->Count = MaxStack;

                GiveOrSwapStack(OriginalCount);
            }

            GiveOrSwap();
        }
    }
    else
        GiveOrSwap();
}

std::unordered_map<std::string, std::vector<FVector>> Waypoints;

extern uint64_t ApplyCharacterCustomization;
extern uint64_t NotifyGameMemberAdded_;

int32 PlayerBotID = 0;
void AFortPlayerControllerAthena::ServerCheat(UObject* Context, FFrame& Stack)
{
    FString Msg;
    Stack.StepCompiledIn(&Msg);
    Stack.IncrementCode();
    auto PlayerController = (AFortPlayerControllerAthena*)Context;
    auto GameMode = (AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode;

    auto fullCommand = Msg.ToString();

    std::vector<UEAllocatedString> args;

    size_t pos = 0, lastPos = 0;
    while ((pos = fullCommand.find(' ', lastPos)) != std::string::npos)
    {
        args.push_back(fullCommand.substr(lastPos, pos - lastPos));

        lastPos = pos + 1;
    }

    args.push_back(fullCommand.substr(lastPos));

    if (args.size() == 0)
    {
    _help:
        PlayerController->ClientMessage(FString(LR"(Command List:
    cheat startaircraft - Starts the battle bus
    cheat resumesafezone - Resumes the storm
    cheat pausesafezone - Pauses the storm
    cheat skipsafezone - Skips to the next safe zone
    cheat startshrinksafezone - Starts shrinking the safe zone
    cheat infiniteammo - Toggles infinite ammo
    cheat infinitemats - Toggles infinite materials
    cheat gravity <Scale> - Sets the gravity scale
    cheat changename <Name> - Changes your player name
    cheat keepinventory - Toggles keeping inventory on death
    cheat spawnactor <class/path> - Spawns an actor near your location
    cheat sethealth <amount> - Sets your pawn's health (0-100)
    cheat setshield <amount> - Sets your pawn's shield (0-100)
    cheat demospeed <Speed> - Sets the speed of the server
    cheat god - Toggles god mode
    cheat speed <Speed> - Sets the player's movement speed
    cheat timeofday <Hour> - Sets the time of day (0-23)
    cheat pausetimeofday - Pauses/Unpauses the time of day
    cheat spawnbot - Spawns a player bot at your location (WIP)
    cheat startevent - Starts the event for the current version
    cheat tp <X> <Y> <Z> - Teleports to a location
    cheat launch <X> <Y> <Z> - Launches the player
    cheat savewaypoint - Saves your current location as a waypoint
    cheat waypoint <Name> - Loads a saved waypoint
    cheat mods - Lists the mod slots on your held weapon
    cheat mod list - Lists every weapon mod on this build
    cheat mod <name> [force] - Puts a weapon mod on your held weapon
    cheat mod all / clear / rand / fun - Maxes out, clears, randomizes or chaos-rolls your mods
    cheat skydive - Toggles skydiving
    cheat giveitem <WID/path> <Count = 1> - Gives you an item
    cheat give <alias>[_rarity] <Count = 1> - Fast item give (ex: give pump_vr, give scar_sr, give minis 6)
    cheat sendmsg <message> - Broadcasts a message to every player
    cheat spawnpickup <WID/path> <Count = 1> - Spawns a pickup at your player's location
    cheat spawnactor <class/path> - Spawns an actor at your location + 5 meters)"),
                                        FName(), 1);
    }


    else
    {
        auto& command = args[0];
        std::transform(command.begin(), command.end(), command.begin(), tolower);

        if (command == "startaircraft" || command == "startbus" || command == "bus")
        {
            if (UFortGameStateComponent_BattleRoyaleGamePhaseLogic::GetDefaultObj())
            {
                auto GamePhaseLogic = UFortGameStateComponent_BattleRoyaleGamePhaseLogic::Get(UWorld::GetWorld());

                GamePhaseLogic->StartAircraftPhase();
                PlayerController->ClientMessage(FString(L"Started the aircraft!"), FName(), 1.f);
            }
            else
            {
                UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"startaircraft"), nullptr);
                PlayerController->ClientMessage(FString(L"Started the aircraft!"), FName(), 1.f);
            }
        }

        else if (command == "sendmessage" || command == "sendmsg" || command == "say" || command == "broadcast")
        {
            if (args.size() < 2)
            {
                PlayerController->ClientMessage(FString(L"Usage: sendmsg <message>"), FName(), 1.f);
                return;
            }

            std::string msgStr;

            for (size_t i = 1; i < args.size(); i++)
            {
                msgStr += std::string(args[i].begin(), args[i].end());
                if (i + 1 < args.size())
                    msgStr += " ";
            }

            std::wstring msgW(msgStr.begin(), msgStr.end());
            FString Message(msgW.c_str());
            auto Text = UKismetTextLibrary::Conv_StringToText(Message);

            TArray<AFortPlayerControllerAthena*> Receivers;
            Utils::GetAll<AFortPlayerControllerAthena>(Receivers);

            for (auto& Receiver : Receivers)
            {
                if (!Receiver)
                    continue;

                Receiver->ClientSendConfirmationMessage(Text, false);

                if (!AFortPlayerControllerAthena::ClientSendConfirmationMessage__Ptr)
                    Receiver->ClientMessage(Message, FName(), 1.f);
            }

            Receivers.Free();

            return;
        }

        else if (command == "resumesafezone" || command == "r_zone")
        {
            UFortGameStateComponent_BattleRoyaleGamePhaseLogic::bPausedZone = false;
            if (GameMode->HasbSafeZonePaused())
                GameMode->bSafeZonePaused = false;
            UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"startsafezone"), nullptr);
            PlayerController->ClientMessage(FString(L"Resumed the safe zone."), FName(), 1.f);
        }
        else if (command == "pausesafezone")
        {
            UFortGameStateComponent_BattleRoyaleGamePhaseLogic::bPausedZone = true;
            if (GameMode->HasbSafeZonePaused())
                GameMode->bSafeZonePaused = true;
            UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"pausesafezone"), nullptr);
            PlayerController->ClientMessage(FString(L"Paused the safe zone."), FName(), 1.f);
        }
        else if (command == "skipsafezone" || command == "skipzone")
        {
            if (GameMode->HasSafeZoneIndicator())
            {
                if (GameMode->SafeZoneIndicator)
                {
                    GameMode->SafeZoneIndicator->SafeZoneStartShrinkTime = (float)UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());
                    GameMode->SafeZoneIndicator->SafeZoneFinishShrinkTime = GameMode->SafeZoneIndicator->SafeZoneStartShrinkTime + 0.05f;
                }
            }
            else
            {
                auto GamePhaseLogic = UFortGameStateComponent_BattleRoyaleGamePhaseLogic::Get(UWorld::GetWorld());

                if (GamePhaseLogic->SafeZoneIndicator)
                {
                    GamePhaseLogic->SafeZoneIndicator->SafeZoneStartShrinkTime = (float)UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());
                    GamePhaseLogic->SafeZoneIndicator->SafeZoneFinishShrinkTime = GamePhaseLogic->SafeZoneIndicator->SafeZoneStartShrinkTime + 0.05f;
                }
            }

            PlayerController->ClientMessage(FString(L"Currently skipping the zone."), FName(), 1.f);
            // UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"skipsafezone"), nullptr);
        }
        else if (command == "startshrinksafezone" || command == "startzone")
        {
            auto GameMode = (AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode;
            if (GameMode->HasSafeZoneIndicator())
            {
                if (GameMode->SafeZoneIndicator)
                    GameMode->SafeZoneIndicator->SafeZoneStartShrinkTime = (float)UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());
            }
            else
            {
                auto GamePhaseLogic = UFortGameStateComponent_BattleRoyaleGamePhaseLogic::Get(UWorld::GetWorld());

                if (GamePhaseLogic->SafeZoneIndicator)
                    GamePhaseLogic->SafeZoneIndicator->SafeZoneStartShrinkTime = (float)UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());
            }

            PlayerController->ClientMessage(FString(L"Started shrinking the zone."), FName(), 1.f);

            // UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"startshrinksafezone"), nullptr);
        }
        else if (command == "infiniteammo" || command == "infammo")
            GameRuleConfig::bInfiniteAmmo ^= 1;
        else if (command == "infinitemats" || command == "infmats")
            GameRuleConfig::bInfiniteMats ^= 1;

        else if (command == "infiniteall" || command == "infall")
        {
            GameRuleConfig::bInfiniteAmmo ^= 1;
            GameRuleConfig::bInfiniteMats ^= 1;
        }

        else if (command == "demospeed")
        {
            if (args.size() != 2)
            {
                PlayerController->ClientMessage(FString(L"Wrong number of arguments!"), FName(), 1.f);
                return;
            }

            auto ws = L"demospeed " + UEAllocatedWString(args[1].begin(), args[1].end());

            UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(ws.c_str()), nullptr);
            PlayerController->ClientMessage(FString(L"Modified the server's demospeed!"), FName(), 1.f);
        }
        else if (command == "god")
        {
            bool bUseMin = false;

            if (args.size() > 1)
            {
                std::string FullCommand = args[1].c_str();
                std::transform(FullCommand.begin(), FullCommand.end(), FullCommand.begin(), tolower);

                if (FullCommand == "min" || FullCommand == "minimum")
                    bUseMin = true;
            }

            if (!PlayerController->MyFortPawn || !PlayerController->MyFortPawn->HealthSet)
                return;

            float MinValue = bUseMin ? 1.f : 100.f;
            auto& Health = PlayerController->MyFortPawn->HealthSet->Health;

            if (VersionInfo.FortniteVersion >= 21)
            {
                PlayerController->Pawn->bCanBeDamaged ^= 1;
                PlayerController->ClientMessage(FString(L"Toggled god mode!"), FName(), 1.f);
                return;
            }
            else if (Health.Minimum != MinValue)
            {
                Health.Minimum = MinValue;
                PlayerController->MyFortPawn->HealthSet->OnRep_Health(Health);

                if (bUseMin)
                    PlayerController->ClientMessage(FString(L"Minimum Health God mode enabled!"), FName(), 1);
                else
                    PlayerController->ClientMessage(FString(L"God mode enabled!"), FName(), 1);
            }
            else
            {
                Health.Minimum = 0.f;
                PlayerController->MyFortPawn->HealthSet->OnRep_Health(Health);

                PlayerController->ClientMessage(FString(L"God mode disabled!"), FName(), 1);
            }
        }
        else if (command == "speed")
        {
            float Speed = 1.0f;

            if (args.size() > 1)
            {
                try
                {
                    Speed = std::stof(std::string(args[1]));
                }
                catch (...)
                {
                    PlayerController->ClientMessage(FString(L"Invalid speed value"), FName(), 1.f);
                    return;
                }
            }

            auto Pawn = PlayerController->Pawn;

            if (!Pawn)
            {
                PlayerController->ClientMessage(FString(L"No pawn to set speed"), FName(), 1.f);
                return;
            }

            static auto SetMovementSpeedFn = Pawn->GetFunction("SetMovementSpeed");

            if (!SetMovementSpeedFn)
                SetMovementSpeedFn = Pawn->GetFunction("SetMovementSpeedMultiplier");

            if (!SetMovementSpeedFn)
                return;

            Pawn->ProcessEvent(SetMovementSpeedFn, &Speed);
            PlayerController->ClientMessage(FString(L"Set player speed!"), FName(), 1.f);
        }
        else if (command == "gravity")
        {
            if (args.size() < 2)
            {
                PlayerController->ClientMessage(FString(L"Usage: gravity <multiplier>"), FName(), 1.f);
                return;
            }

            auto Pawn = PlayerController->Pawn;

            if (!Pawn)
                return;

            float Multiplier = 1.0f;

            try
            {
                std::string argStr(args[1].begin(), args[1].end());
                Multiplier = std::stof(argStr);
            }
            catch (...)
            {
                PlayerController->ClientMessage(FString(L"Invalid multiplier!"), FName(), 1.f);
                return;
            }

            Pawn->SetGravityMultiplier(Multiplier);

            PlayerController->ClientMessage(FString(L"Gravity multiplier set!"), FName(), 1.f);
        }
        else if (command == "changename" || command == "name")
        {
            if (args.size() < 2)
            {
                PlayerController->ClientMessage(FString(L"Please include a phrase/name you'd want to change to!"), FName(), 1);
                return;
            }

            std::string nameStr;

            for (size_t i = 1; i < args.size(); i++)
            {
                nameStr += std::string(args[i].begin(), args[i].end());
                if (i + 1 < args.size())
                    nameStr += " ";
            }

            if (nameStr.empty())
            {
                PlayerController->ClientMessage(FString(L"Invalid name!"), FName(), 1);
                return;
            }

            std::wstring nameW(nameStr.begin(), nameStr.end());
            FString NewName(nameW.c_str());

            if (!PlayerController)
                return;

            PlayerController->ServerChangeName(NewName);

            PlayerController->ClientMessage(FString(L"Changed the player's name!"), FName(), 1.f);
        }
        else if (command == "pausetimeofday" || command == "pausetime" || command == "pt" || command == "ptime")
        {
            static bool bIsPaused = false;

            float Speed = bIsPaused ? 1.f : 0.f;

            UFortKismetLibrary::SetTimeOfDaySpeed(UWorld::GetWorld(), Speed);

            if (bIsPaused)
                PlayerController->ClientMessage(FString(L"Unpaused time of day!"), FName(), 1.f);
            else
                PlayerController->ClientMessage(FString(L"Paused time of day!"), FName(), 1.f);

            bIsPaused ^= 1;
        }
        else if (command == "mods" || command == "mod")
        {
            WeaponMods::Discover();

            auto Say = [&](const std::string& Text, float Time)
            {
                BORON_LOG("[Boron][Mods] %s\n", Text.c_str());
                PlayerController->ClientMessage(FString(std::wstring(Text.begin(), Text.end()).c_str()), FName(), Time);
            };

            std::string Sub = args.size() >= 2 ? std::string(args[1]) : std::string();
            std::transform(Sub.begin(), Sub.end(), Sub.begin(), [](unsigned char c) { return (char)tolower(c); });

            if (command == "mod" && (Sub.empty() || Sub == "list" || Sub == "help"))
            {
                WeaponMods::Rediscover();

                std::string Out = "Weapon Mods | cheat mod <name>";

                for (int Cat = 0; Cat < WeaponMods::ModCategory_Count; Cat++)
                {
                    std::string Line;

                    for (auto Mod : WeaponMods::Discovered)
                        if (WeaponMods::Category(Mod) == Cat)
                            Line += std::string(Line.empty() ? "" : ", ") + Mod->Name.ToString().c_str();

                    if (!Line.empty())
                        Out += std::string("\n== ") + WeaponMods::CategoryName(Cat) + " ==\n" + Line;
                }

                Out += "\nAliases: reddot holo p2x sniper supp muzzle vert angled speedgrip laser speed drum";
                Out += "\nOther: all (max out) | clear | rand | fun (chaos)";

                Say(Out, 10.f);
                return;
            }

            auto Pawn = (AFortPlayerPawnAthena*)PlayerController->Pawn;

            if (!Pawn || !Pawn->HasCurrentWeapon() || !Pawn->CurrentWeapon)
            {
                Say("Hold a weapon first!", 1.f);
                return;
            }

            auto Held = (AFortWeapon*)Pawn->CurrentWeapon;

            if (!WeaponMods::IsSupported(Held))
            {
                Say("This build has no weapon mods.", 1.f);
                return;
            }

            if (command == "mods")
            {
                auto& Slots = Held->WeaponModSlots;
                std::string Out = "Slots on held weapon: " + std::to_string(Slots.Num()) + " | mods available: " + std::to_string((int)WeaponMods::Discovered.size());

                for (int i = 0; i < Slots.Num(); i++)
                {
                    auto& S = Slots.Get(i, FFortWeaponModSlot::Size());
                    Out += "\n  [" + std::to_string(i) + "] " + (S.WeaponMod ? S.WeaponMod->Name.ToString().c_str() : "<empty>");
                }

                Say(Out, 6.f);
                return;
            }

            if (Sub == "clear")
            {
                WeaponMods::ClearAll(Held);
                Say("Cleared all weapon mods!", 3.f);
                return;
            }

            auto SlotSummary = [&]() -> std::string
            {
                auto& Slots = Held->WeaponModSlots;
                std::string Out;

                for (int i = 0; i < Slots.Num(); i++)
                {
                    auto& S = Slots.Get(i, FFortWeaponModSlot::Size());

                    if (S.WeaponMod)
                        Out += std::string(Out.empty() ? "" : ", ") + S.WeaponMod->Name.ToString().c_str();
                }

                return Out.empty() ? std::string("<none>") : Out;
            };

            if (Sub == "all" || Sub == "max")
            {
                WeaponMods::ClearAll(Held);

                std::string WeaponName = Held->HasWeaponData() && Held->WeaponData ? std::string(Held->WeaponData->Name.ToString().c_str()) : std::string();
                int Applied = 0;

                for (int Cat = 0; Cat < WeaponMods::ModCategory_Count; Cat++)
                {
                    std::vector<const UFortWeaponModItemDefinition*> Pool;

                    for (auto Mod : WeaponMods::Discovered)
                        if (WeaponMods::Category(Mod) == Cat && WeaponMods::IsCompatible(Mod, WeaponName, Held->HasWeaponData() ? (const UFortItemDefinition*)Held->WeaponData : nullptr)
                            && WeaponMods::Lower(Mod->Name.ToString().c_str()).find("ironsights") == std::string::npos)
                            Pool.push_back(Mod);

                    if (Pool.empty())
                        continue;

                    std::string Reason;

                    if (WeaponMods::Apply(Held, Pool[rand() % Pool.size()], true, &Reason))
                        Applied++;
                }

                Say("Maxed out: " + std::to_string(Applied) + " mods -> " + SlotSummary(), 5.f);
                return;
            }

            if (Sub == "rand" || Sub == "random" || Sub == "fun" || Sub == "funny" || Sub == "chaos")
            {
                bool bChaos = Sub == "fun" || Sub == "funny" || Sub == "chaos";
                int Applied = WeaponMods::ApplyRandom(Held, bChaos);

                Say((bChaos ? std::string("FUN MODE: ") : std::string("Applied ")) + std::to_string(Applied) + " random mods!", 3.f);
                return;
            }

            bool bForce = false;

            for (size_t i = 2; i < args.size(); i++)
            {
                std::string Flag = std::string(args[i]);
                std::transform(Flag.begin(), Flag.end(), Flag.begin(), [](unsigned char c) { return (char)tolower(c); });

                if (Flag == "force" || Flag == "-f")
                    bForce = true;
            }

            auto Picked = WeaponMods::Resolve(Sub);

            if (!Picked)
            {
                std::string Near;
                int NearCount = 0;

                for (auto Mod : WeaponMods::Discovered)
                {
                    auto Lowered = WeaponMods::Lower(Mod->Name.ToString().c_str());

                    for (size_t c = 0; c < Sub.size() && NearCount < 5; c++)
                    {
                        if (Sub.size() - c < 3)
                            break;

                        if (Lowered.find(Sub.substr(c)) != std::string::npos)
                        {
                            Near += std::string(Near.empty() ? "" : ", ") + Mod->Name.ToString().c_str();
                            NearCount++;
                            break;
                        }
                    }
                }

                Say(std::string("No mod matched '") + Sub + "'." + (Near.empty() ? std::string(" Run 'cheat mod list'.") : std::string(" Did you mean: ") + Near), 5.f);
                return;
            }

            std::string Reason;

            if (WeaponMods::Apply(Held, Picked, bForce, &Reason))
                Say(std::string("Applied ") + Picked->Name.ToString().c_str() + " -> " + SlotSummary(), 4.f);
            else
                Say(std::string("Failed to apply ") + Picked->Name.ToString().c_str() + " (" + Reason + ") - add 'force' to override", 3.f);
        }
        else if (command == "sethealth")
        {
            if (args.size() < 2)
            {
                PlayerController->ClientMessage(FString(L"Please choose an amount to set your health to!"), FName(), 1.f);
                return;
            }

            auto Pawn = PlayerController->Pawn;

            if (!Pawn)
            {
                PlayerController->ClientMessage(FString(L"No pawn!"), FName(), 1.f);
                return;
            }

            float Health = 100.f;

            try
            {
                Health = std::stof(std::string(args[1]));
            }
            catch (...)
            {
            }

            Pawn->SetHealth(Health);
            PlayerController->ClientMessage(FString(L"Set pawn health!"), FName(), 1.f);
        }
        else if (command == "setshield")
        {
            if (args.size() < 2)
            {
                PlayerController->ClientMessage(FString(L"Please choose an amount to set your shield to!"), FName(), 1.f);
                return;
            }

            auto Pawn = PlayerController->Pawn;

            if (!Pawn)
            {
                PlayerController->ClientMessage(FString(L"No pawn!"), FName(), 1.f);
                return;
            }

            float Shield = 100.f;

            try
            {
                Shield = std::stof(std::string(args[1]));
            }
            catch (...)
            {
            }

            Pawn->SetShield(Shield);
            PlayerController->ClientMessage(FString(L"Set pawn shield!"), FName(), 1.f);
        }
        else if (command == "keepinv" || command == "keepinventory")
        {
            GameRuleConfig::bKeepInventory ^= 1;
            PlayerController->ClientMessage(FString(L"Toggled keep inventory!"), FName(), 1.f);
        }
        else if (command == "timeofday" || command == "time" || command == "t")
        {
            if (args.size() < 2)
            {
                PlayerController->ClientMessage(FString(L"Wrong number of arguments!"), FName(), 1.f);
                return;
            }

            float NewTOD = 0.f;
            try
            {
                NewTOD = std::stof(std::string(args[1]));
            }
            catch (...)
            {
            }

            UFortKismetLibrary::SetTimeOfDay(UWorld::GetWorld(), NewTOD);
            PlayerController->ClientMessage(FString(L"Set time of day!"), FName(), 1.f);
        }
        else if (command == "spawnbot" || command == "bot")
        {
            if (!PlayerController->Pawn)
                return;

            auto CallerController = PlayerController;
            int Count = 1;

            if (args.size() >= 2)
            {
                try
                {
                    Count = std::stoi(args[1].c_str(), nullptr);
                }
                catch (...)
                {
                }
            }

            for (int i = 0; i < Count; i++)
            {
                auto Transform = PlayerController->Pawn->GetTransform();

                auto GameMode = (AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode;
                auto GameState = GameMode->GameState;
                // auto PlayerController = (AFortPlayerControllerAthena*)UWorld::SpawnActor(GameMode->PlayerControllerClass, FVector{});
                auto Pawn = (AFortPlayerPawnAthena*)UWorld::SpawnActor(GameMode->DefaultPawnClass, Transform);
                auto PlayerController = (AFortPlayerControllerAthena*)UWorld::SpawnActor(FindObject<UClass>(L"/Game/Athena/Athena_PlayerController.Athena_PlayerController_C"), Transform);
                // auto PlayerState = PlayerController->PlayerState;

                if (!PlayerController || !Pawn)
                    continue;

                PlayerController->Possess(Pawn);
                PlayerController->MyFortPawn = Pawn; // dont't ask, crashes on 27+

                auto PlayerState = (AFortPlayerStateAthena*)UWorld::SpawnActor(AFortPlayerStateAthena::StaticClass(), Transform);

                PlayerState->SetOwner(PlayerController);

                PlayerController->PlayerState = PlayerState;
                PlayerController->OnRep_PlayerState();

                Pawn->PlayerState = PlayerState;
                Pawn->OnRep_PlayerState();

                Pawn->SetMaxHealth(100.f);
                // Pawn->SetHealth(100.f);

                auto TeamHasHuman = [&](uint8_t Team)
                {
                    for (auto& Alive : GameMode->AlivePlayers)
                    {
                        auto AlivePS = Alive ? ((AFortPlayerControllerAthena*)Alive)->PlayerState : nullptr;
                        if (AlivePS && AlivePS->TeamIndex == Team && !AlivePS->bIsABot)
                            return true;
                    }
                    return false;
                };
                uint8_t BotTeam = AFortGameMode::PickTeam(GameMode, 0, PlayerController);
                for (int Guard = 0; Guard < 200 && TeamHasHuman(BotTeam); Guard++)
                    BotTeam = AFortGameMode::PickTeam(GameMode, 0, PlayerController);
                PlayerState->TeamIndex = BotTeam;
                if (PlayerState->HasSquadId())
                    PlayerState->SquadId = PlayerState->TeamIndex - 3;
                if (PlayerState->HasbIsABot())
                    PlayerState->bIsABot = true;

                if (GameState->HasGameMemberInfoArray())
                {
                    auto Member = (FGameMemberInfo*)malloc(FGameMemberInfo::Size());
                    memset((PBYTE)Member, 0, FGameMemberInfo::Size());

                    Member->MostRecentArrayReplicationKey = -1;
                    Member->ReplicationID = -1;
                    Member->ReplicationKey = -1;
                    Member->TeamIndex = PlayerState->TeamIndex;
                    Member->SquadId = PlayerState->SquadId;
                    Member->MemberUniqueId = PlayerState->UniqueId;

                    GameState->GameMemberInfoArray.Members.Add(*Member, FGameMemberInfo::Size());
                    GameState->GameMemberInfoArray.MarkItemDirty(*Member);

                    auto NotifyGameMemberAdded = (void (*)(AFortGameStateAthena*, uint8_t, uint8_t, FUniqueNetIdRepl*))NotifyGameMemberAdded_;
                    if (NotifyGameMemberAdded)
                        NotifyGameMemberAdded(GameState, Member->SquadId, Member->TeamIndex, &Member->MemberUniqueId);

                    free(Member);
                }

                for (auto& AbilitySet : AFortGameMode::AbilitySets)
                    PlayerState->AbilitySystemComponent->GiveAbilitySet(AbilitySet);

                /*PlayerController->WorldInventory = (AFortInventory*)UWorld::SpawnActor(AFortInventory::StaticClass(), FVector{});
                PlayerController->WorldInventory->SetOwner(PlayerController);
                PlayerController->WorldInventory->InventoryType = 0;*/
                // PlayerController->bHasInitializedWorldInventory = true;

                GameState->PlayersLeft++;
                GameState->OnRep_PlayersLeft();

                GameMode->AlivePlayers.Add(PlayerController);

                static auto Commando = FindObject(L"/Game/Athena/Heroes/HID_001_Athena_Commando_F.HID_001_Athena_Commando_F", nullptr);
                static auto Commando2 = FindObject(L"/Game/Athena/Heroes/HID_Commando_Athena_01.HID_Commando_Athena_01", nullptr);
                PlayerState->HeroType = Commando ? Commando : Commando2;

                static auto CharacterPartsOffset = PlayerState->GetOffset("CharacterParts", 0x100000);

                if (CharacterPartsOffset == -1)
                {
                    static auto CharacterPartsOff = PlayerState->GetOffset("CharacterParts");
                    if (CharacterPartsOff == -1)
                        CharacterPartsOff = PlayerState->GetOffset("LocalCharacterParts");
                    auto& CharacterParts = GetFromOffset<const UObject* [0x6]>(PlayerState, CharacterPartsOff);

                    static auto Head = FindObject<UObject>(L"/Game/Characters/CharacterParts/Female/Medium/Heads/F_Med_Head1.F_Med_Head1");
                    static auto Body = FindObject<UObject>(L"/Game/Characters/CharacterParts/Female/Medium/Bodies/F_Med_Soldier_01.F_Med_Soldier_01");
                    static auto Backpack = FindObject<UObject>(L"/Game/Characters/CharacterParts/Backpacks/NoBackpack.NoBackpack");

                    CharacterParts[0] = Head;
                    CharacterParts[1] = Body;
                    CharacterParts[3] = Backpack;
                }
                else
                {
                    static auto CharacterPartsOff = PlayerState->GetOffset("CharacterParts");
                    auto& CustomCharacterParts = GetFromOffset<FCustomCharacterParts>(PlayerState, CharacterPartsOff);
                    static auto PartsOffset = FCustomCharacterParts::StaticStruct()->GetOffset("Parts");
                    auto& CharacterParts = GetFromOffset<const UObject* [0x6]>(&CustomCharacterParts, PartsOffset);

                    static auto Head = FindObject<UObject>(L"/Game/Characters/CharacterParts/Female/Medium/Heads/F_Med_Head1.F_Med_Head1");
                    static auto Body = FindObject<UObject>(L"/Game/Characters/CharacterParts/Female/Medium/Bodies/F_Med_Soldier_01.F_Med_Soldier_01");
                    static auto Backpack = FindObject<UObject>(L"/Game/Characters/CharacterParts/Backpacks/NoBackpack.NoBackpack");

                    CharacterParts[0] = Head;
                    CharacterParts[1] = Body;
                    CharacterParts[3] = Backpack;
                }

                if (ApplyCharacterCustomization)
                {
                    if (VersionInfo.EngineVersion >= 5.4)
                        ((void (*)(AActor*, AFortPlayerPawnAthena*, int))ApplyCharacterCustomization)(PlayerState, Pawn, 0);
                    else
                        ((void (*)(AActor*, AFortPlayerPawnAthena*))ApplyCharacterCustomization)(PlayerState, Pawn);
                }

                PlayerBotID++;
                std::string Name = "Erbium Bot (#" + std::to_string(PlayerBotID) + ")";

                std::wstring WideName(Name.begin(), Name.end());

                FString BotName = FString(WideName.c_str());

                if (std::floor(VersionInfo.FortniteVersion) < 9)
                {
                    PlayerController->ServerChangeName(BotName);
                }
                else
                {
                    GameMode->ChangeName(PlayerController, BotName, true);
                }

                PlayerState->OnRep_PlayerName();

                /*static auto DefaultPickaxe = FindObject<UFortItemDefinition>(L"/Game/Athena/Items/Weapons/WID_Harvest_Pickaxe_Athena_C_T01.WID_Harvest_Pickaxe_Athena_C_T01");

                PlayerController->WorldInventory->GiveItem(DefaultPickaxe);

                static auto SmartItem	DefClass = FindClass("FortSmartBuildingItemDefinition");

                for (int i = 0; i < GameMode->StartingItems.Num(); i++)
                {
                    auto& StartingItem = GameMode->StartingItems.Get(i, FItemAndCount::Size());

                    if (StartingItem.Count && (!SmartItemDefClass || !StartingItem.Item->IsA(SmartItemDefClass)))
                        PlayerController->WorldInventory->GiveItem(StartingItem.Item, StartingItem.Count);
                }*/

                // CallerController->ClientMessage(FString(L"Spawned a player bot!"), FName(), 1.f); // todo: fix
            }
        }

        else if (command == "spawnai" || command == "ai")
        {
            PlayerController->ClientMessage(FString(L"TODO: Spawn AI pawn with brain knoledge :P"), FName(), 1.f);
        }

        else if (command == "startevent" || command == "event")
        {
            Events::StartEvent();
            PlayerController->ClientMessage(FString(L"Event started!"), FName(), 1);
        }

        else if (command == "teleport" || command == "tp")
        {
            PlayerController->CheatManager;

            if (!PlayerController->CheatManager)
            {
                PlayerController->ClientMessage(FString(L"CheatManager is null!"), FName(), 1.f);
                return;
            }

            PlayerController->CheatManager->Teleport();
            PlayerController->CheatManager= nullptr;
            PlayerController->ClientMessage(FString(L"Teleported where you looked at!"), FName(), 1.f);
        }

        else if (command == "bugitgo" || command == "tpgo")
        {
            if (args.size() != 4)
            {
                PlayerController->ClientMessage(FString(L"Wrong number of arguments!"), FName(), 1.f);
                return;
            }

            double X = 0., Y = 0., Z = 0.;

            X = strtod(args[1].c_str(), nullptr);
            Y = strtod(args[2].c_str(), nullptr);
            Z = strtod(args[3].c_str(), nullptr);

            if (PlayerController->Pawn)
            {
                PlayerController->Pawn->K2_SetActorLocation(FVector(X, Y, Z), false, nullptr, true);
                PlayerController->ClientMessage(FString(L"Teleported to location!"), FName(), 1.f);
            }
        }
        else if (command == "launch" || command == "launchpawn")
        {
            if (args.size() != 4)
            {
                PlayerController->ClientMessage(FString(L"Wrong number of arguments!"), FName(), 1.f);
                return;
            }

            double X = 0., Y = 0., Z = 0.;

            X = strtod(args[1].c_str(), nullptr);
            Y = strtod(args[2].c_str(), nullptr);
            Z = strtod(args[3].c_str(), nullptr);

            if (PlayerController->Pawn)
            {
                PlayerController->Pawn->LaunchCharacterJump(FVector(X, Y, Z), false, nullptr, true);  // this one doesnt kill the palyer i think?? idk bro :sob:
                PlayerController->ClientMessage(FString(L"Launched player!"), FName(), 1.f);
            }
        }
        else if (command == "savewaypoint" || command == "savelocation" || command == "saveloc" || command == "s") // i like ts
        {
            if (args.size() < 2)
            {
                PlayerController->ClientMessage(FString(L"Please provide a phrase to save the waypoint to."), FName(), 1.f);
                return;
            }

            auto Pawn = PlayerController->Pawn;

            if (!Pawn)
            {
                PlayerController->ClientMessage(FString(L"Couldn't find a pawn!"), FName(), 1.f);
                return;
            }

            FVector PawnLocation(Pawn->K2_GetActorLocation().X, Pawn->K2_GetActorLocation().Y, Pawn->K2_GetActorLocation().Z);

            if (PawnLocation.X == 0.0f && PawnLocation.Y == 0.0f && PawnLocation.Z == 0.0f)
            {
                PlayerController->ClientMessage(FString(L"Failed to save a waypoint."), FName(), 1.f);
                return;
            }

            std::string Phrase = args[1].c_str();

            auto It = Waypoints.find(Phrase);

            if (It != Waypoints.end())
            {
                if (args.size() >= 3 && (args[2] == "override" || args[2] == "o"))
                {
                    It->second.clear();
                    It->second.push_back(PawnLocation);

                    PlayerController->ClientMessage(FString(L"Waypoint overridden successfully!"), FName(), 1.f);
                }
                else
                {
                    PlayerController->ClientMessage(FString(L"A waypoint with this phrase already exists! Use 'waypoint {phrase} override' to override it."), FName(), 1);
                }
            }
            else
            {
                std::vector<FVector> Locations;
                Locations.push_back(PawnLocation);
                Waypoints[Phrase] = Locations;

                PlayerController->ClientMessage(FString(L"Waypoint saved! Use \" cheat waypoint (phrase) \" to teleport to that location!"), FName(), 1);
            }
        }
        else if (command == "waypoint" || command == "w" || command == "loc" || command == "location") // i like the name better
        {
            if (args.size() < 2)
            {
                PlayerController->ClientMessage(FString(L"Please provide a waypoint phrase to teleport to."), FName(), 1.f);
                return;
            }

            std::string Phrase = args[1].c_str();

            auto It = Waypoints.find(Phrase);

            if (It == Waypoints.end() || It->second.empty())
            {
                PlayerController->ClientMessage(FString(L"A saved waypoint with this phrase was not found!"), FName(), 1.f);
                return;
            }

            const auto& WaypointList = It->second;

            if (args.size() >= 3 && (args[2] == "previous" || args[2] == "p"))
            {
                if (WaypointList.size() < 2)
                {
                    PlayerController->ClientMessage(FString(L"No previous waypoint available for this phrase!"), FName(), 1.f);
                    return;
                }

                FVector Destination = Waypoints[Phrase][Waypoints[Phrase].size() - 2];

                auto Pawn = PlayerController->Pawn;

                if (Pawn)
                {
                    Pawn->K2_TeleportTo(Destination, Pawn->K2_GetActorRotation(), false, true);
                    Pawn->LaunchCharacterJump(FVector(0.0f, 0.0f, -10000000.0f), false, nullptr, true);
                    PlayerController->ClientMessage(FString(L"Teleported to previous waypoint!"), FName(), 1.f);
                }
                else
                {
                    PlayerController->ClientMessage(FString(L"Couldn't find a pawn to teleport!"), FName(), 1.f);
                }
            }
            else
            {
                FVector Destination = WaypointList.back();

                if (Destination.X == 0.0f && Destination.Y == 0.0f && Destination.Z == 0.0f)
                {
                    PlayerController->ClientMessage(FString(L"Waypoint is invalid (0, 0, 0)! Aborting teleport."), FName(), 1.f);
                    return;
                }

                auto Pawn = PlayerController->Pawn;

                if (Pawn)
                {
                    Pawn->K2_TeleportTo(Destination, Pawn->K2_GetActorRotation(), false, true);
                    Pawn->LaunchCharacterJump(FVector(0.0f, 0.0f, -10000000.0f), false, nullptr, true);
                    PlayerController->ClientMessage(FString(L"Teleported to waypoint!"), FName(), 1.f);
                }
                else
                {
                    PlayerController->ClientMessage(FString(L"Couldn't find a pawn to teleport!"), FName(), 1.f);
                }
            }
        }
        else if (command == "itemalias" || command == "alias")
        {
            _AliasList:
            PlayerController->ClientMessage(FString(LR"(Item Alias List:
            - Pump Shotgun
            pump_c - Common
            pump_uc - Uncommon
            pump_r - Rare
            pump_sr - Epic
            pump_vr - Legendary

            - Tactical Shotgun
            tac_c - Common
            tac_uc - Uncommon
            tac_r - Rare
            tac_sr - 
            
)"),
                                            FName(), 1);
                /*
                { "pump", "Pump Shotgun" },
            { "pumpvr", "Pump Shotgun" },
            { "tac", "Tactical Shotgun" },
            { "tacshotgun", "Tactical Shotgun" },
            { "combatshotgun", "Combat Shotgun" },
            { "combatsg", "Combat Shotgun" },
            { "charge", "Charge Shotgun" },
            { "chargesg", "Charge Shotgun" },
            { "heavyshotgun", "Heavy Shotgun" },
            { "leversg", "Lever Action Shotgun" },
            { "drumsg", "Drum Shotgun" },
            { "doublebarrel", "Double Barrel Shotgun" },
            { "scar", "Assault Rifle" },
            { "ar", "Assault Rifle" },
            { "assault", "Assault Rifle" },
            { "burst", "Burst Assault Rifle" },
            { "burstar", "Burst Assault Rifle" },
            { "heavyar", "Heavy Assault Rifle" },
            { "scoped", "Scoped Assault Rifle" },
            { "scopedar", "Scoped Assault Rifle" },
            { "tacar", "Tactical Assault Rifle" },
            { "famas", "Burst Assault Rifle" },
            { "infantry", "Infantry Rifle" },
            { "hunting", "Hunting Rifle" },
            { "smg", "Submachine Gun" },
            { "submachine", "Submachine Gun" },
            { "tacsmg", "Tactical Submachine Gun" },
            { "compact", "Compact SMG" },
            { "compactsmg", "Compact SMG" },
            { "suppressedsmg", "Suppressed Submachine Gun" },
            { "p90", "Compact SMG" },
            { "pistol", "Pistol" },
            { "revolver", "Revolver" },
            { "deagle", "Hand Cannon" },
            { "handcannon", "Hand Cannon" },
            { "suppressedpistol", "Suppressed Pistol" },
            { "dualpistols", "Dual Pistols" },
            { "sixshooter", "Six Shooter" },
            { "tacpistol", "Tactical Pistol" },
            { "sniper", "Bolt-Action Sniper Rifle" },
            { "bolt", "Bolt-Action Sniper Rifle" },
            { "boltsniper", "Bolt-Action Sniper Rifle" },
            { "heavysniper", "Heavy Sniper Rifle" },
            { "semisniper", "Semi-Auto Sniper Rifle" },
            { "autosniper", "Automatic Sniper Rifle" },
            { "huntingrifle", "Hunting Rifle" },
            { "rpg", "Rocket Launcher" },
            { "rocket", "Rocket Launcher" },
            { "rocketlauncher", "Rocket Launcher" },
            { "grenadelauncher", "Grenade Launcher" },
            { "gl", "Grenade Launcher" },
            { "quadlauncher", "Quad Launcher" },
            { "guidedmissile", "Guided Missile" },
            { "minigun", "Minigun" },
            { "lmg", "Light Machine Gun" },
            { "grenade", "Grenade" },
            { "nade", "Grenade" },
            { "clinger", "Clinger" },
            { "stink", "Stink Bomb" },
            { "shockwave", "Shockwave Grenade" },
            { "impulse", "Impulse Grenade" },
            { "boogie", "Boogie Bomb" },
            { "remoteexplosives", "Remote Explosives" },
            { "c4", "Remote Explosives" },
            { "dynamite", "Dynamite" },
            { "bandages", "Bandages" },
            { "bandage", "Bandages" },
            { "medkit", "Med-Kit" },
            { "shield", "Shield Potion" },
            { "shieldpotion", "Shield Potion" },
            { "minishield", "Small Shield Potion" },
            { "minis", "Small Shield Potion" },
            { "slurp", "Slurp Juice" },
            { "chugjug", "Chug Jug" },
            { "chug", "Chug Jug" },
            { "chugsplash", "Chug Splash" },
            { "splash", "Chug Splash" },
            { "medmist", "Med Mist" },
            { "wood", "Wood" },
            { "brick", "Stone" },
            { "stone", "Stone" },
            { "metal", "Metal" },
            { "lightammo", "Light Bullets" },
            { "mediumammo", "Medium Bullets" },
            { "heavyammo", "Heavy Bullets" },
            { "shellammo", "Shells" },
            { "rocketammo", "Rockets" },
            { "launchpad", "Launch Pad" },
            { "cozycampfire", "Cozy Campfire" },
            { "campfire", "Cozy Campfire" },
            { "porta", "Port-A-Fort" },
            { "portafort", "Port-A-Fort" },
            { "portfort", "Port-A-Fort"},
            { "bush", "Bush" },
            { "grappler", "Grappler" },
            { "rifttogo", "Rift-To-Go" },
            { "balloons", "Balloons" }
                */
            return;
        }


        else if (command == "give")
        {
            if (args.size() != 2 && args.size() != 3)
            {
                PlayerController->ClientMessage(FString(L"Usage: give <alias>[_rarity] [count]   (ex: give pump_vr, give scar_sr, give minis 6)"), FName(), 1.f);
                return;
            }

            std::string NameToken, RarityName;
            if (!BoronItems::Resolve(std::string(args[1].c_str()), NameToken, RarityName))
            {
                PlayerController->ClientMessage(FString(L"Unknown alias! Try: pump, tac, scar, ar, burst, bolt, heavysniper, hunting, deagle, smg, rpg, gl, minis, shield, medkit..."), FName(), 1.f);
                return;
            }

            int32 Count = 1;
            if (args.size() == 3)
            {
                Count = strtol(args[2].c_str(), nullptr, 10);
                if (Count <= 0)
                    Count = 1;
            }

            int64 WantedRarity = -1;
            if (!RarityName.empty())
            {
                auto RarityEnum = EFortRarity::StaticEnum();
                auto Names = *(TArray<TPair<FName, int64>>*)(__int64(RarityEnum) + Offsets::UEnumNames);

                for (int i = 0; i < Names.Num(); i++)
                {
                    auto& Pair = Names[i];
                    auto str = Pair.Key().ToString();
                    auto colcolIdx = str.find_last_of("::");
                    auto RealName = colcolIdx == -1 ? str : str.substr(colcolIdx + 1);

                    if (BoronItems::ToLower(std::string(RealName.c_str())) == BoronItems::ToLower(RarityName))
                    {
                        WantedRarity = Pair.Value();
                        break;
                    }
                }
            }

            auto TokenLower = BoronItems::ToLower(NameToken);
            const UFortItemDefinition* Best = nullptr;
            int BestScore = 0;

            for (int i = 0; i < TUObjectArray::Num(); i++)
            {
                auto Object = TUObjectArray::GetObjectByIndex(i);
                if (!Object || !Object->Class || Object->IsDefaultObject() || !Object->IsA<UFortWorldItemDefinition>())
                    continue;
                auto Item = (UFortWorldItemDefinition*)Object;

                if (WantedRarity != -1 && Item->Rarity != WantedRarity)
                    continue;

                FString Name = UKismetTextLibrary::Conv_TextToString(Item->HasDisplayName() ? Item->DisplayName : Item->ItemName);
                std::string NameStr = Name.GetData() ? BoronItems::ToLower(std::string(Name.ToString().c_str())) : std::string();

                int Score = 0;
                if (NameStr == TokenLower)
                    Score = 4;
                else if (!NameStr.empty() && NameStr.find(TokenLower) != std::string::npos)
                    Score = 2;
                else
                    continue;

                auto Path = UKismetSystemLibrary::GetPathName(Item).ToString();
                if (Path.find("Athena") != std::string::npos || Path.find("athena") != std::string::npos)
                    Score += 1;

                if (Score > BestScore)
                {
                    BestScore = Score;
                    Best = (const UFortItemDefinition*)Item;
                }
            }

            if (!Best)
            {
                PlayerController->ClientMessage(FString(L"Item does not exist on this build (or wrong rarity)!"), FName(), 1.f);
                return;
            }

            if (!PlayerController->WorldInventory)
                return;

            int ClipSize = 0;
            auto UncastedDef = (UFortItemDefinition*)Best;
            if (auto Gadget = UncastedDef->Cast<UFortGadgetItemDefinition>())
                UncastedDef = (UFortItemDefinition*)Gadget->GetWeaponItemDefinition();
            if (auto Weapon = UncastedDef->Cast<UFortWeaponItemDefinition>())
                if (auto Stats = AFortInventory::GetStats(Weapon))
                    ClipSize = Stats->ClipSize;

            PlayerController->WorldInventory->GiveItem(Best, Count, ClipSize);
            PlayerController->ClientMessage(FString(L"Gave item!"), FName(), 1.f);
        }
        else if (command == "giveitem" || command == "grantitem")
        {
            if (args.size() != 2 && args.size() != 3)
            {
                PlayerController->ClientMessage(FString(L"Wrong number of arguments!"), FName(), 1.f);
                return;
            }

            auto ItemDefinition = FindObject<UFortItemDefinition>(UEAllocatedWString(args[1].begin(), args[1].end()));
            if (!ItemDefinition)
                ItemDefinition = TUObjectArray::FindObject<UFortItemDefinition>(args[1].c_str());

            if (!ItemDefinition)
                return PlayerController->ClientMessage(FString(L"Failed to find item! Try passing it as a path or check your spelling & casing"), FName(), 1);

            int32 Count = 1;

            if (args.size() == 3)
            {
                Count = strtol(args[2].c_str(), nullptr, 10);
                if (Count <= 0)
                    Count = 1;
            }

            // auto ItemEntry = AFortInventory::MakeItemEntry(ItemDefinition, Count, 0);
            // PlayerController->InternalPickup(ItemEntry);
            // free(ItemEntry);
            auto Pawn = PlayerController->Pawn;

            if (!Pawn)
                return;

            FVector FinalLoc = Pawn ? Pawn->K2_GetActorLocation() : FVector();

            FVector ForwardVector = Pawn ? Pawn->GetActorForwardVector() : FVector();
            ForwardVector.Z = 0.0f;
            ForwardVector.Normalize();

            FinalLoc = FinalLoc + ForwardVector * 450.f;
            FinalLoc.Z += 50.f;

            const float RandomAngleVariation = ((float)rand() * 0.00109866634f) - 18.f;
            const float FinalAngle = RandomAngleVariation * 0.017453292519943295f;

            FinalLoc.X += cos(FinalAngle) * 100.f;
            FinalLoc.Y += sin(FinalAngle) * 100.f;

            auto Pickup = AFortInventory::SpawnPickup(FinalLoc, ItemDefinition, Count, 0, EFortPickupSourceTypeFlag::GetOther(), EFortPickupSpawnSource::GetUnset(), Pawn);

            if (!Pickup)
            {
                PlayerController->WorldInventory->GiveItem(ItemDefinition, Count);
                PlayerController->ClientMessage(FString(L"Gave item!"), FName(), 1.f);
                return;
            }

            Pawn->ServerHandlePickup(Pickup, Pickup->PickupLocationData.FlyTime, FVector(), true);
            PlayerController->ClientMessage(FString(L"Gave item!"), FName(), 1.f);
            // PlayerController->WorldInventory->GiveItem(ItemDefinition, Count);
        }
        else if (command == "spawnpickup")
        {
            if (args.size() != 2 && args.size() != 3)
            {
                PlayerController->ClientMessage(FString(L"Wrong number of arguments!"), FName(), 1.f);
                return;
            }

            auto ItemDefinition = FindObject<UFortItemDefinition>(UEAllocatedWString(args[1].begin(), args[1].end()));
            if (!ItemDefinition)
                ItemDefinition = TUObjectArray::FindObject<UFortItemDefinition>(args[1].c_str());

            if (!ItemDefinition)
                return PlayerController->ClientMessage(FString(L"Failed to find item! Try passing it as a path or check your spelling & casing"), FName(), 1);

            long Count = 1;

            if (args.size() == 3)
                Count = strtol(args[2].c_str(), nullptr, 10);

            if (PlayerController->Pawn)
            {
                AFortInventory::SpawnPickup(PlayerController->Pawn->K2_GetActorLocation(), ItemDefinition, Count, 0, EFortPickupSourceTypeFlag::GetTossed(), EFortPickupSpawnSource::GetUnset(),
                                            PlayerController->Pawn);
                PlayerController->ClientMessage(FString(L"Spawned pickup!"), FName(), 1.f);
            }
        }
        else if (command == "spawnactor" || command == "summon" || command == "summonactor")
        {
            if (args.size() != 2)
            {
                PlayerController->ClientMessage(FString(L"Wrong number of arguments!"), FName(), 1.f);
                return;
            }

            if (!PlayerController->Pawn)
                return;

            auto Loc = PlayerController->Pawn->K2_GetActorLocation();
            Loc.Z += 200.f;

            auto Class = FindObject<UClass>(UEAllocatedWString(args[1].begin(), args[1].end()).c_str());

            if (!Class)
                Class = FindClass(args[1].c_str());

            if (Class)
            {
                UWorld::SpawnActor(Class, Loc);
                PlayerController->ClientMessage(FString(L"Spawned actor!"), FName(), 1.f);
            }
            else
            {
                return PlayerController->ClientMessage(FString(L"Failed to find class! Try passing it as a path or check your spelling & casing"), FName(), 1);
            }
        }

        // we fucking lobe this shit
        auto CustomShit = [&](bool bForceSkyDiveThePalyer)
        {
            auto Pawn = PlayerController->Pawn;
            if (!Pawn)
                return;

            Pawn->SetInVortex(bForceSkyDiveThePalyer);
            if (bForceSkyDiveThePalyer)
            {
                std::thread([=]() {
                    std::this_thread::sleep_for(std::chrono::seconds(1));
                    if (PlayerController && PlayerController->Pawn)
                    {
                        PlayerController->Pawn->SetInVortex(false);
                    }
                }).detach();
            }
        };

        if (command == "skydive")
        {
            
            auto Pawn = PlayerController->Pawn;
            if (!Pawn)
                return;
            
            static bool bInVortex = false;
            bInVortex ^= 1;

            Pawn->SetInVortex(bInVortex);
        }

        else if (command == "test1")
        {

             FVector TargetLocation = FVector(0.0f, 0.0f, 10000.0f);
             FRotator TargetRotation{};


            PlayerController->Pawn->K2_TeleportTo(TargetLocation, TargetRotation);
            CustomShit(true);
            PlayerController->ClientMessage(FString(L"Teleported in the Sky at: X=0 Y=0"), FName(), 1.f);

        }

        else if (command == "center" || command == "00")
        {

            if (VersionInfo.FortniteVersion >= 1.7 && VersionInfo.FortniteVersion <= 10.40)
            {
                FVector TargetLocation = FVector(0.0f, 0.0f, 2770.f);
                FRotator TargetRotation{};

                PlayerController->Pawn->K2_TeleportTo(TargetLocation, TargetRotation);
            }

            
            if (VersionInfo.FortniteVersion >= 11.00 && VersionInfo.FortniteVersion <= 18.40)
            {
                FVector TargetLocation = FVector(0.0f, 0.0f, 4000.f);
                FRotator TargetRotation{};

                PlayerController->Pawn->K2_TeleportTo(TargetLocation, TargetRotation);
            }

            if (VersionInfo.FortniteVersion >= 19.00 && VersionInfo.FortniteVersion <= 22.40)
            {
                FVector TargetLocation = FVector(0.0f, 0.0f, 3400.f);
                FRotator TargetRotation{};

                PlayerController->Pawn->K2_TeleportTo(TargetLocation, TargetRotation);
            }
            
        }

        else if (command == "resetbuilds" || command == "reset")
        {
            TArray<ABuildingSMActor*> Builds;
            Utils::GetAll<ABuildingSMActor>(Builds);

            for (auto& Build : Builds)
                if (Build->bPlayerPlaced)
                
                    if (FConfig::GuiShit::bPlayBuildsResetAnimation)
                    {
                        Build->K2_DestroyActor();
                    }
                    /* else
                    {  // crashes for no reason idk ill fix later
                        Build->SilentDie();
                    }*/
                    // TODO: (DONE!) we need a way to play and not player the breaking animation woild be good for ch4+ builds cuz of the new grapics they tank ur fps :sob:
                
            Builds.Free();
        }
        else if (command == "fly")
        {
            // really, this should be done on client asw.
            PlayerController->MyFortPawn->bActorEnableCollision = true;
            auto MovementComp = PlayerController->MyFortPawn->CharacterMovement;

            MovementComp->bCheatFlying ^= 1;
            MovementComp->SetMovementMode(MovementComp->bCheatFlying ? 5 : 3, 67);  
            PlayerController->ClientMessage(MovementComp->bCheatFlying ? FString(L"Flying is now enabled!") : FString("Flying is now disabled!"), FName(), 1.f);
            PlayerController->ClientMessage(FString(L"Use 'flyspeed <n>' to change the flying speed!"), FName(), 1.f);
        }
        else if (command == "flyspeed")
        {
            if (args.size() != 2)
            {
                PlayerController->ClientMessage(FString(L"Wrong number of arguments!"), FName(), 1.f);
                return;
            }

            int Index = 1;

            try
            {
                Index = std::stoi(args[1].c_str(), nullptr);
            }
            catch (...)
            {
            }

            PlayerController->FlyingModifierIndex = Index;
            PlayerController->OnRep_FlyingModifierIndex();
        }
        else
            goto _help;
    }
}

extern bool bDidntFind;
static void SetCosmeticLoadoutController3430(void* Comp, void* Loadout)
{
    const uint64 B = Memcury::PE::GetModuleBase();
    auto Cur = (uint8*)Comp + 0xC0;

    if (((bool (*)(void*, void*))(B + 0x8409004))(Loadout, Cur))
        return;

    *((uint8*)Comp + 0x3BC) |= 1;
    ((void (*)(void*, void*))(B + 0x83EE824))(Cur, Loadout);
    ((void (*)(void*))(B + 0xC7614B4))(Comp);

    if (auto Pawn = ((uint8 * (*)(void*))(B + 0x230356C))(Comp))
        if (auto PawnComp = *(void**)(Pawn + 0x25E0))
            ((void (*)(void*))(B + 0xC1DE95C))(PawnComp);

    ((void (*)(void*))(B + 0xC73679C))(Comp);

    auto Owner = *(uint8**)((uint8*)Comp + 0xA8);
    if (Owner && *(void**)(Owner + 0x2E8))
        ((void (*)(void*, void*))(B + 0xC754B44))(Comp, *(void**)(Owner + 0x2E8));
}

void AFortPlayerControllerAthena::ServerSetMultiProductCosmeticLoadout_(UObject* Context, FFrame& Stack)
{
    auto PlayerController = (AFortPlayerControllerAthena*)Context;

    static uint64 SetLoadoutCtrl = Offsets::FortniteCL == 35447195   ? 0x8f450c0
                                   : Offsets::FortniteCL == 35815136 ? 0x8fd5cc8
                                   : Offsets::FortniteCL == 36253989 ? 0x90827f8
                                   : Offsets::FortniteCL == 36348034 ? 0x90bce48
                                   : Offsets::FortniteCL == 36600465 ? 0x90f13fc
                                   : Offsets::FortniteCL == 36874825 ? 0x912efb8
                                   : Offsets::FortniteCL == 37076506 ? 0x90d7e40
                                   : Offsets::FortniteCL == 37324991 ? 0x9001310
                                   : Offsets::FortniteCL == 37770125 ? 0x94729e8
                                   : Offsets::FortniteCL == 38202817 ? 0x9672f80
                                   : Offsets::Is3300() ? Offsets::Cl3300(0x998075C)
                                   : Offsets::FortniteCL == 39768313 ? 0xc1629c8
                                   : Offsets::FortniteCL == 41753727 ? 0xd0f234c
                                                                     : 0;

    static auto CosmeticCompClass = FindClass("FortControllerComponent_CosmeticLoadout");
    auto CosmeticComp = PlayerController && CosmeticCompClass ? (UFortControllerComponent_CosmeticLoadout*)PlayerController->GetComponentByClass((UClass*)CosmeticCompClass) : nullptr;

    if (Offsets::FortniteCL == 41588354 && CosmeticComp && Stack.Locals)
    {
        SetCosmeticLoadoutController3430(CosmeticComp, Stack.Locals);

        static int sn3430 = 0;
        if (sn3430++ < 10)
            BORON_LOG("[Boron][Cosmetics] 34.30 SetCosmeticLoadoutController(RPC loadout) rebuilt, OG skipped\n");
    }
    else if (SetLoadoutCtrl && CosmeticComp && Stack.Locals)
    {
        ((void (*)(void*, void*))(Memcury::PE::GetModuleBase() + SetLoadoutCtrl))(CosmeticComp, Stack.Locals);

        static int sn = 0;
        if (sn++ < 10)
            BORON_LOG("[Boron][Cosmetics] SetCosmeticLoadoutController(RPC loadout) direct, OG skipped (rva 0x%llX)\n", (unsigned long long)SetLoadoutCtrl);
    }
    else
        ServerSetMultiProductCosmeticLoadout_OG(Context, Stack);

    if (VersionInfo.EngineVersion < 5.4 || !PlayerController)
        return;

    auto Pawn = PlayerController->MyFortPawn ? (AActor*)PlayerController->MyFortPawn : (AActor*)PlayerController->Pawn;

    int slots = -1;
    if (CosmeticComp && CosmeticComp->HasCosmeticLoadout())
        slots = CosmeticComp->CosmeticLoadout.Slots.Num();

    static int n = 0;
    if (n++ < 10)
        BORON_LOG("[Boron][Cosmetics] ServerSetMultiProductCosmeticLoadout #%d PC=%p comp=%p slots=%d pawn=%p PS=%p\n",
               n, (void*)PlayerController, (void*)CosmeticComp, slots, (void*)Pawn, (void*)PlayerController->PlayerState);

    if (CosmeticComp && CosmeticComp->HasActiveArchetypes())
    {
        static int archOff = -2;
        if (archOff == -2)
        {
            archOff = -1;
            if (auto Fn = Stack.GetCurrentNativeFunction())
                archOff = (int)Fn->GetOffset("Archetypes");
        }

        int rpcNum = -1;
        TArray<FCosmeticLoadoutActiveArchetype>* InArch = nullptr;
        if (archOff >= 0)
        {
            InArch = (TArray<FCosmeticLoadoutActiveArchetype>*)(__int64(Stack.Locals) + archOff);
            rpcNum = InArch->Num();
        }

        int compNum = CosmeticComp->ActiveArchetypes.Num();

        static int an = 0;
        if (an++ < 10)
            BORON_LOG("[Boron][Cosmetics] archetypes: rpc=%d comp=%d archOff=0x%X\n", rpcNum, compNum, archOff);

        if (compNum == 0 && rpcNum > 0)
        {
            auto sz = FCosmeticLoadoutActiveArchetype::Size();
            auto buf = FMemory::Malloc(sz * rpcNum);
            memcpy(buf, InArch->Data, sz * rpcNum);
            CosmeticComp->ActiveArchetypes.Data = (FCosmeticLoadoutActiveArchetype*)buf;
            CosmeticComp->ActiveArchetypes.NumElements = rpcNum;
            CosmeticComp->ActiveArchetypes.MaxElements = rpcNum;

            if (an <= 10)
                BORON_LOG("[Boron][Cosmetics] archetypes: copied %d from RPC\n", rpcNum);
        }

        CosmeticComp->OnRep_CosmeticLoadout();
        CosmeticComp->OnRep_ActiveArchetypes();

        static int onr = 0;
        if (onr++ < 10)
            BORON_LOG("[Boron][Cosmetics] ctrl OnRep_CosmeticLoadout + OnRep_ActiveArchetypes fired\n");
    }

    if (!Pawn || !PlayerController->PlayerState)
        return;

    UFortKismetLibrary::UpdatePlayerCustomCharacterPartsVisualization(PlayerController->PlayerState);

    if (!UFortKismetLibrary::UpdatePlayerCustomCharacterPartsVisualization__Ptr && ApplyCharacterCustomization)
        ((void (*)(AActor*, AActor*, int))ApplyCharacterCustomization)(PlayerController->PlayerState, Pawn, 0);
}

#if 0
static void TryWeaponUpgrade(AFortPlayerControllerAthena* PC, uint8 InteractionByte);
#endif

void AFortPlayerControllerAthena::ServerAttemptInteract_(UObject* Context, FFrame& Stack)
{
    AActor* ReceivingActor = *(AActor**)Stack.Locals;
    /*AActor* ReceivingActor;
    UObject* InteractComponent;
    uint8_t InteractType;
    UObject* OptionalObjectData;
    uint8_t InteractionBeingAttempted;
    int32 RequestID;

    Stack.StepCompiledIn(&ReceivingActor);
    Stack.StepCompiledIn(&InteractComponent);
    Stack.StepCompiledIn(&InteractType);
    Stack.StepCompiledIn(&OptionalObjectData);
    Stack.StepCompiledIn(&InteractionBeingAttempted);
    Stack.StepCompiledIn(&RequestID);
    Stack.IncrementCode();*/

    AFortPlayerControllerAthena* PlayerController = nullptr;

    static auto bIsComp = Context->IsA(FindClass("FortControllerComponent_Interaction"));
    if (bIsComp)
        PlayerController = (AFortPlayerControllerAthena*)((UActorComponent*)Context)->GetOwner();
    else
        PlayerController = (AFortPlayerControllerAthena*)Context;

    auto Pawn = (AFortPlayerPawnAthena*)PlayerController->Pawn;

    if (VersionInfo.EngineVersion >= 5.4)
    {
        static int itr = 0;

        if (itr++ < 25)
            BORON_LOG("[Boron][Pickup] ServerAttemptInteract #%d actor=%p class=%s\n", itr, (void*)ReceivingActor,
                   ReceivingActor ? ReceivingActor->Class->Name.ToString().c_str() : "null");
    }

    auto sendStat = [&]()
    {
        if (!ReceivingActor)
            return;

        FGameplayTagContainer TargetTags{};

        auto Interface = (IGameplayTagAssetInterface*)ReceivingActor->GetInterface(IGameplayTagAssetInterface::StaticClass());
        if (Interface)
        {
            auto GetOwnedGameplayTags = (void (*)(IGameplayTagAssetInterface*, FGameplayTagContainer*))Interface->Vft[0x2];
            GetOwnedGameplayTags(Interface, &TargetTags);
            // Interface->GetOwnedGameplayTags(&TargetTags);
        }

        PlayerController->GetQuestManager(1)->SendStatEvent(PlayerController, EFortQuestObjectiveStatEvent::GetInteract(), 1, false, ReceivingActor, TargetTags);

        // TargetTags.GameplayTags.Free();
        // TargetTags.ParentTags.Free();
    };

    if (ReceivingActor && NPCConversation::TryStart(PlayerController, ReceivingActor))
    {
        sendStat();
        return;
    }

#if 0
    if (ReceivingActor && VersionInfo.FortniteVersion >= 11.0 && VersionInfo.FortniteVersion < 15.0)
    {
        auto ActorName = ReceivingActor->Class->Name.ToString();
        if (ActorName.find("Wumba") != std::string::npos || ActorName.find("WeaponUpgrade") != std::string::npos)
        {
            uint8 InteractionByte = *(uint8*)(__int64(Stack.Locals) + 0x20);
            BORON_LOG("[Boron][Wumba] interact actor=%s byte=%d\n", ActorName.c_str(), (int)InteractionByte);
            TryWeaponUpgrade(PlayerController, InteractionByte);
        }
    }
#endif

    static auto WeaponUpgradeClass = FindClass("BuildingItemWeaponUpgradeActor");
    if (ReceivingActor && WeaponUpgradeClass && ReceivingActor->IsA(WeaponUpgradeClass))
    {
        static auto InteractionOffset = Stack.Node ? ((const UStruct*)Stack.Node)->GetOffset("InteractionBeingAttempted") : (uint32)-1;
        uint8 InteractionBeingAttempted = *(uint8*)(Stack.Locals + (InteractionOffset != (uint32)-1 ? InteractionOffset : 0x20));
        WeaponUpgrade::UseBench(PlayerController, ReceivingActor, InteractionBeingAttempted, [&]() { ServerAttemptInteract_OG(Context, Stack); });
        sendStat();
        return;
    }

    if (auto Container = bDidntFind ? ReceivingActor->Cast<ABuildingContainer>() : nullptr)
        UFortLootPackage::SpawnLootHook(Container);
    else if (auto Vehicle = ReceivingActor->Cast<AFortAthenaVehicle>())
    {
        ServerAttemptInteract_OG(Context, Stack);
        sendStat();

        UFortVehicleSeatWeaponComponent* SeatWeaponComponent = nullptr;

        if (Vehicle)
            SeatWeaponComponent = (UFortVehicleSeatWeaponComponent*)Vehicle->GetComponentByClass(UFortVehicleSeatWeaponComponent::StaticClass());
        else if (auto CharacterVehicle = Pawn->Cast<AFortCharacterVehicle>())
            SeatWeaponComponent = (UFortVehicleSeatWeaponComponent*)CharacterVehicle->GetComponentByClass(UFortVehicleSeatWeaponComponent::StaticClass());

        if (SeatWeaponComponent)
        {
            UFortVehicleSeatComponent* SeatComponent = nullptr;

            if (Vehicle)
                SeatComponent = (UFortVehicleSeatComponent*)Vehicle->GetComponentByClass(UFortVehicleSeatComponent::StaticClass());
            else if (auto CharacterVehicle = Pawn->Cast<AFortCharacterVehicle>())
                SeatComponent = (UFortVehicleSeatComponent*)CharacterVehicle->GetComponentByClass(UFortVehicleSeatComponent::StaticClass());

            auto SeatIdx = SeatComponent->FindSeatIndex(Pawn);
            UFortWeaponItemDefinition* Weapon = nullptr;

            for (int i = 0; i < SeatWeaponComponent->WeaponSeatDefinitions.Num(); i++)
            {
                auto& WeaponDefinition = SeatWeaponComponent->WeaponSeatDefinitions.Get(i, FWeaponSeatDefinition::Size());

                if (WeaponDefinition.SeatIndex != SeatIdx)
                    continue;

                Weapon = WeaponDefinition.VehicleWeapon;
                break;
            }

            if (Weapon)
            {
                printf("Weapon: %s\n", Weapon->Name.ToString().c_str());
                auto Item = PlayerController->WorldInventory->GiveItem(Weapon, 1, AFortInventory::GetStats(Weapon)->ClipSize);
                auto ItemEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry) { return entry.ItemDefinition == Weapon; }, FFortItemEntry::Size());

                auto OldWeapon = Pawn->CurrentWeapon;

                PlayerController->ServerExecuteInventoryItem(ItemEntry->ItemGuid);
                PlayerController->ClientEquipItem(ItemEntry->ItemGuid, true);
                if (Pawn->HasPreviousWeapon())
                    Pawn->PreviousWeapon = OldWeapon;

                auto Weapon = (AFortWeapon*)Pawn->CurrentWeapon;

                if (Weapon)
                {
                    auto RepWeaponInfo = (FMountedWeaponInfoRepped*)malloc(FMountedWeaponInfoRepped::Size());

                    if (RepWeaponInfo->HasHostVehicleCached())
                    {
                        RepWeaponInfo->HostVehicleCached.ObjectPointer = Vehicle;
                        RepWeaponInfo->HostVehicleCached.InterfacePointer = Vehicle->GetInterface(IFortVehicleInterface::StaticClass());
                    }
                    else
                        RepWeaponInfo->HostVehicleCachedActor = Vehicle;
                    RepWeaponInfo->HostVehicleSeatIndexCached = SeatIdx;
                    // is this shit suposed to be the Nitro Cars  guns? WTF
                    static auto DualClass = FindClass("FortWeaponRangedDualForVehicle");

                    if (Weapon->IsA(DualClass))
                    {
                        static auto MountedWeaponInfoReppedOff = Weapon->GetOffset("MountedWeaponInfoRepped");
                        static auto OnRep_MountedWeaponInfoRepped = Weapon->GetFunction("OnRep_MountedWeaponInfoRepped");
                        *(FMountedWeaponInfoRepped*)(__int64(Weapon) + MountedWeaponInfoReppedOff) = *RepWeaponInfo;
                        Weapon->Call(OnRep_MountedWeaponInfoRepped);
                    }
                    else
                    {
                        static auto MountedWeaponInfoReppedOff = Weapon->GetOffset("MountedWeaponInfoRepped");
                        static auto OnRep_MountedWeaponInfoRepped = Weapon->GetFunction("OnRep_MountedWeaponInfoRepped");
                        *(FMountedWeaponInfoRepped*)(__int64(Weapon) + MountedWeaponInfoReppedOff) = *RepWeaponInfo;
                        Weapon->Call(OnRep_MountedWeaponInfoRepped);
                    }

                    free(RepWeaponInfo);
                }
            }
        }
        return;
    }
    else if (auto CollectorActor = ReceivingActor->Cast<ABuildingItemCollectorActor>())
    {
        CollectorActor->ControllingPlayer = PlayerController;

        auto Collection = CollectorActor->ItemCollections.Search([&](FCollectorUnitInfo& Coll) { return Coll.InputItem == CollectorActor->ActiveInputItem; }, FCollectorUnitInfo::Size());

        if (!Collection)
        {
            CollectorActor->bCurrentInteractionSuccess = false;
            CollectorActor->ControllingPlayer = nullptr;
            CollectorActor->Call(CollectorActor->GetFunction("BlueprintOnInteract"), PlayerController->MyFortPawn);
            ServerAttemptInteract_OG(Context, Stack);
            sendStat();
            return;
        }

        float Cost = Collection->InputCount.Evaluate((float)CollectorActor->StartingGoalLevel);
        if (Cost > 0)
        {
            auto ItemP = PlayerController->WorldInventory->Inventory.ItemInstances.Search([&](UFortWorldItem* entry) { return entry->ItemEntry.ItemDefinition == Collection->InputItem; });

            if (!ItemP || (*ItemP)->ItemEntry.Count < (int)Cost)
            {
                CollectorActor->bCurrentInteractionSuccess = false;
                CollectorActor->ControllingPlayer = nullptr;
                CollectorActor->Call(CollectorActor->GetFunction("BlueprintOnInteract"), Pawn);
                // CollectorActor->PlayVendFailFX();
                ServerAttemptInteract_OG(Context, Stack);
                sendStat();
                return;
            }

            auto itemEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry) { return entry.ItemDefinition == Collection->InputItem; }, FFortItemEntry::Size());
            auto Item = *ItemP;

            /*for (int i = 0; i < itemEntry->StateValues.Num(); i++)
            {
                auto& StateValue = itemEntry->StateValues.Get(i, FFortItemEntryStateValue::Size());

                if (StateValue.StateType != 2)
                    continue;

                StateValue.IntValue = 0;
            }*/

            itemEntry->Count -= (int)Cost;
            if (itemEntry->Count <= 0)
                PlayerController->WorldInventory->Remove(itemEntry->ItemGuid);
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
        }

        CollectorActor->ClientPausedActiveInputItem = CollectorActor->ActiveInputItem;
        CollectorActor->bCurrentInteractionSuccess = true;
        CollectorActor->Call(CollectorActor->GetFunction("BlueprintOnInteract"), Pawn);
        // CollectorActor->PlayVendFX();
    }
    else if (auto LockDevice = ReceivingActor->Cast<ABuildingProp_LockDevice>())
    {
        printf("yo %s\n", LockDevice->LockableObject->Name.ToString().c_str());
        LockDevice->CurrentLockState = 1;
        LockDevice->OnRep_CurrentLockState();
    }

    ServerAttemptInteract_OG(Context, Stack);
    sendStat();
    // return bIsComp ? (void)callOG(((UFortControllerComponent_Interaction*)Context), Stack.GetCurrentNativeFunction(), ServerAttemptInteract, ReceivingActor, InteractComponent,
    // InteractType, OptionalObjectData, InteractionBeingAttempted, RequestID) : callOG(PlayerController, Stack.GetCurrentNativeFunction(), ServerAttemptInteract, ReceivingActor,
    // InteractComponent, InteractType, OptionalObjectData, InteractionBeingAttempted, RequestID);
}

void AFortPlayerControllerAthena::ServerDropAllItems(UObject* Context, FFrame& Stack)
{
    UFortItemDefinition* IgnoreItemDef;

    Stack.StepCompiledIn(&IgnoreItemDef);
    Stack.IncrementCode();
    auto PlayerController = (AFortPlayerControllerAthena*)Context;
    printf("ServerDropAllItems[Ignore %s]\n", IgnoreItemDef ? IgnoreItemDef->Name.ToString().c_str() : nullptr);

    auto Loc = PlayerController->MyFortPawn->K2_GetActorLocation();
    for (int i = 0; i < PlayerController->WorldInventory->Inventory.ReplicatedEntries.Num(); i++)
    {
        auto& Entry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Get(i, FFortItemEntry::Size());

        if (Entry.ItemDefinition != IgnoreItemDef && Entry.ItemDefinition->CanBeDropped())
        {
            AFortInventory::SpawnPickup(Loc, Entry, EFortPickupSourceTypeFlag::GetPlayer(), EFortPickupSpawnSource::GetUnset(), PlayerController->MyFortPawn);
            PlayerController->WorldInventory->Remove(Entry.ItemGuid);
        }
    }
}

void (*OnUnEquipOG)(AFortWeapon*);
void OnUnEquip(AFortWeapon* Weapon)
{
    static int UnEquipLogs = 0;
    if (Offsets::IsSeason34() && UnEquipLogs++ < 30)
        BORON_LOG("[Boron][UnEquip] %s abilitySets=%d\n", Weapon && Weapon->WeaponData ? Weapon->WeaponData->Name.ToString().c_str() : "?", Weapon ? Weapon->EquippedAbilitySetHandles.Num() : -1);
    AFortInventory::RemoveWeaponAbilities(Weapon);

    return OnUnEquipOG(Weapon);
}

class UFortHeldObjectComponent : public UActorComponent
{
public:
    UCLASS_COMMON_MEMBERS(UFortHeldObjectComponent);

    DEFINE_PROP(EquippedWeaponItemDefinition, TSoftObjectPtr<UFortItemDefinition>);
    DEFINE_PROP(HeldObjectState, uint8);
    DEFINE_PROP(OwningPawn, AFortPlayerPawnAthena*);
    DEFINE_PROP(PreviousOwningPawn, TWeakObjectPtr<AFortPlayerPawnAthena>);
    DEFINE_PROP(GrantedWeaponItem, TWeakObjectPtr<UFortWorldItem>);
    DEFINE_PROP(GrantedWeapon, TWeakObjectPtr<AFortWeapon>);
    DEFINE_PROP(OnHeldObjectOwningPawnChanged, TMulticastInlineDelegate<void()>);
    DEFINE_PROP(OnHeldObjectPickedUp, TMulticastInlineDelegate<void()>);
    DEFINE_PROP(OnHeldObjectDropped, TMulticastInlineDelegate<void()>);

    DEFINE_FUNC(OnRep_OwningPawn, void);
};

void SetHeldObject(AFortPlayerPawnAthena* Pawn, AActor* HeldObject)
{
    auto PlayerController = (AFortPlayerControllerAthena*)Pawn->Controller;

    Pawn->HeldObject = HeldObject;
    PlayerController->bHoldingObject = HeldObject != nullptr;
}

void SetupOwningPawn(UFortHeldObjectComponent* HeldObjectComponent, AFortPlayerPawnAthena* Pawn)
{
    auto HeldObject = (AActor*)HeldObjectComponent->GetOwner();

    if (!HeldObject)
        return;

    HeldObject->FlushNetDormancy();

    if (Pawn)
        HeldObjectComponent->HeldObjectState = 1;

    AFortPlayerPawnAthena* PreviousPawn = nullptr;
    if (HeldObjectComponent->HasOwningPawn())
    {
        auto OldPawn = HeldObjectComponent->OwningPawn;
        HeldObjectComponent->PreviousOwningPawn = !Pawn ? HeldObjectComponent->OwningPawn : nullptr;
        HeldObjectComponent->OwningPawn = Pawn;
        // HeldObjectComponent->OnRep_OwningPawn(OldPawn);
        PreviousPawn = OldPawn;
    }
    else
    {
        // its a weakobjectptr on older builds
        static auto OwningPawnOff = HeldObjectComponent->GetOffset("OwningPawn", 0x8000000);
        auto& OwningPawn = *(TWeakObjectPtr<AFortPlayerPawnAthena>*)(__int64(HeldObjectComponent) + OwningPawnOff);

        HeldObjectComponent->PreviousOwningPawn = !Pawn ? OwningPawn.Get() : nullptr;
        auto OldPawn = OwningPawn.Get();
        OwningPawn = Pawn;
        // HeldObjectComponent->OnRep_OwningPawn(OldPawn);
        PreviousPawn = OldPawn;
    }

    if (Pawn)
        SetHeldObject(Pawn, HeldObject);

    HeldObject->ForceNetUpdate();
    if (HeldObjectComponent->HasOnHeldObjectOwningPawnChanged())
        HeldObjectComponent->OnHeldObjectOwningPawnChanged.Process();
    if (Pawn->HasOnHeldObjectPickedUp())
    {
        if (Pawn)
            Pawn->OnHeldObjectPickedUp.Process(HeldObject);
        else
            PreviousPawn->OnHeldObjectDropped.Process(HeldObject);
    }
}

void PickupHeldObject(UObject* Context, FFrame& Stack)
{
    AFortPlayerPawnAthena* Pawn;

    Stack.StepCompiledIn(&Pawn);
    Stack.IncrementCode();
    auto HeldObjectComponent = (UFortHeldObjectComponent*)Context;

    auto PlayerController = (AFortPlayerControllerAthena*)Pawn->Controller;

    SetupOwningPawn(HeldObjectComponent, Pawn);

    if (!HeldObjectComponent->GrantedWeaponItem.Get())
    {
        auto ItemDefinition = HeldObjectComponent->EquippedWeaponItemDefinition.Get();

        auto Item = PlayerController->WorldInventory->GiveItem(ItemDefinition, 1, 99999);

        if (!Item)
            return;

        auto Weapon = (AFortWeapon*)Pawn->EquipWeaponDefinition(ItemDefinition, Item->ItemEntry.ItemGuid, FFortItemEntry::HasTrackerGuid() ? Item->ItemEntry.TrackerGuid : FGuid(), false);

        if (!Weapon)
            return;
        PlayerController->ClientEquipItem(Item->ItemEntry.ItemGuid, true);

        HeldObjectComponent->GrantedWeapon = Weapon;
        HeldObjectComponent->GrantedWeaponItem = Item;
    }
    HeldObjectComponent->OnHeldObjectPickedUp.Process();
}

void PlaceHeldObject(UObject* Context, FFrame& Stack)
{
    Stack.IncrementCode();
    printf("PlaceHeldObject\n");
}

void ThrowHeldObject(UObject* Context, FFrame& Stack)
{
    FVector DetachLocation;
    FRotator ThrowDirection;

    Stack.StepCompiledIn(&DetachLocation);
    Stack.StepCompiledIn(&ThrowDirection);
    Stack.IncrementCode();
    printf("ThrowHeldObject\n");
}

void DropHeldObject(UObject* Context, FFrame& Stack)
{
    Stack.IncrementCode();
    printf("DropHeldObject\n");
    auto HeldObjectComponent = (UFortHeldObjectComponent*)Context;

    AFortPlayerPawnAthena* OwningPawn = nullptr;

    if (HeldObjectComponent->HasOwningPawn())
        OwningPawn = HeldObjectComponent->OwningPawn;
    else
    {
        // its a weakobjectptr on older builds
        static auto OwningPawnOff = HeldObjectComponent->GetOffset("OwningPawn", 0x8000000);
        OwningPawn = (*(TWeakObjectPtr<AFortPlayerPawnAthena>*)(__int64(HeldObjectComponent) + OwningPawnOff)).Get();
    }
    if (!OwningPawn)
        return;

    auto PlayerController = (AFortPlayerControllerAthena*)OwningPawn->Controller;

    /*auto Item = HeldObjectComponent->GrantedWeaponItem.Get();

    if (!Item)HeldObjectComponent->GrantedWeaponItem
        return;*/
    // printf("GUID: %d %d %d %d, ID: %s\n", Item->ItemEntry.ItemGuid.A, Item->ItemEntry.ItemGuid.B, Item->ItemEntry.ItemGuid.C, Item->ItemEntry.ItemGuid.D,
    // Item->ItemEntry.ItemDefinition->Name.ToString().c_str());

    /*PlayerController->WorldInventory->Remove(Item->ItemEntry.ItemGuid);

    HeldObjectComponent->GrantedWeapon = nullptr;
    HeldObjectComponent->GrantedWeaponItem = nullptr;*/

    HeldObjectComponent->HeldObjectState = 4;

    if (HeldObjectComponent->HasOwningPawn())
    {
        auto OldPawn = HeldObjectComponent->OwningPawn;
        printf("%p\n", OldPawn->PreviousWeapon);
        auto PreviousIns = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry) { return entry.ItemGuid == ((AFortWeapon*)OldPawn->PreviousWeapon)->ItemEntryGuid; },
                                                                                                FFortItemEntry::Size());

        if (PreviousIns)
        {
            auto Weapon = (AFortWeapon*)OldPawn->EquipWeaponDefinition(PreviousIns->ItemDefinition, PreviousIns->ItemGuid, FFortItemEntry::HasTrackerGuid() ? PreviousIns->TrackerGuid : FGuid(), false);

            PlayerController->ClientEquipItem(Weapon->ItemEntryGuid, true);
        }
    }
    else
    {
        // its a weakobjectptr on older builds
        static auto OwningPawnOff = HeldObjectComponent->GetOffset("OwningPawn", 0x8000000);
        auto& OwningPawn = *(TWeakObjectPtr<AFortPlayerPawnAthena>*)(__int64(Context) + OwningPawnOff);

        auto PreviousIns = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry) { return entry.ItemGuid == ((AFortWeapon*)OwningPawn->PreviousWeapon)->ItemEntryGuid; },
                                                                                                FFortItemEntry::Size());

        if (PreviousIns)
        {
            auto Weapon = (AFortWeapon*)OwningPawn->EquipWeaponDefinition(PreviousIns->ItemDefinition, PreviousIns->ItemGuid, FFortItemEntry::HasTrackerGuid() ? PreviousIns->TrackerGuid : FGuid(), false);

            PlayerController->ClientEquipItem(Weapon->ItemEntryGuid, true);
        }
    }

    SetupOwningPawn(HeldObjectComponent, nullptr);
    HeldObjectComponent->OnHeldObjectDropped.Process();
}

void AFortPlayerControllerAthena::SpawnToyInstance(UObject* Context, FFrame& Stack, AActor** Ret)
{
    TSubclassOf<AActor> ToyClass;
    FTransform SpawnPosition;

    Stack.StepCompiledIn(&ToyClass);
    Stack.StepCompiledIn(&SpawnPosition);
    Stack.IncrementCode();
    auto PlayerController = (AFortPlayerControllerAthena*)Context;

    auto Toy = UWorld::SpawnActor(ToyClass, SpawnPosition, PlayerController);
    PlayerController->ActiveToyInstances.Add(Toy);

    *Ret = Toy;
}

void AFortPlayerControllerAthena::EnterAircraft(UObject* Object, AActor* Aircraft)
{
    AFortPlayerControllerAthena* PlayerController = nullptr;

    static auto bIsComp = Object->IsA(FindClass("FortControllerComponent_Aircraft"));
    if (bIsComp)
        PlayerController = (AFortPlayerControllerAthena*)((UActorComponent*)Object)->GetOwner();
    else
        PlayerController = (AFortPlayerControllerAthena*)Object;

    if (!GameRuleConfig::bKeepInventory && PlayerController->WorldInventory)
    {
        UEAllocatedVector<FGuid> GuidsToRemove;
        for (int i = 0; i < PlayerController->WorldInventory->Inventory.ReplicatedEntries.Num(); i++)
        {
            auto& Entry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Get(i, FFortItemEntry::Size());

            if (Entry.ItemDefinition->CanBeDropped())
            {
                // NewPlayer->WorldInventory->Inventory.ReplicatedEntries.Remove(i, FFortItemEntry::Size());
                // i--;
                GuidsToRemove.push_back(Entry.ItemGuid);
            }
            if (VersionInfo.FortniteVersion < 3 && Entry.ItemDefinition->ItemType == EFortItemType::GetWeaponHarvest())
            {
                // PlayerController->ServerExecuteInventoryItem(Entry.ItemGuid);
                // PlayerController->QuickBars->ServerActivateSlotInternal(0, 0, 0.f, true);
            }
        }

        for (auto& Guid : GuidsToRemove)
            PlayerController->WorldInventory->Remove(Guid);

        if (Offsets::Is3400())
            BORON_LOG("[Boron][Aircraft] EnterAircraft cleared %d warmup items\n", (int)GuidsToRemove.size());
    }

    return EnterAircraftOG(Object, Aircraft);
}

class AFortPlayerStartCreative : public AActor
{
public:
    UCLASS_COMMON_MEMBERS(AFortPlayerStartCreative);

    DEFINE_PROP(PlayerStartTags, FGameplayTagContainer);
};
void AFortPlayerControllerAthena::ServerTeleportToPlaygroundLobbyIsland(UObject* Context, FFrame& Stack)
{
    Stack.IncrementCode();

    printf(__FUNCTION__ "\n");
    auto PlayerController = (AFortPlayerControllerAthena*)Context;

    auto GameMode = (AFortGameModeAthena*)UWorld::GetWorld()->AuthorityGameMode;

    static auto CreativePhone = FindObject<UFortWeaponItemDefinition>(L"/Game/Athena/Items/Weapons/Prototype/WID_CreativeTool.WID_CreativeTool");

    auto ItemEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry) { return entry.ItemDefinition == CreativePhone; }, FFortItemEntry::Size());
    if (ItemEntry)
        PlayerController->WorldInventory->Remove(ItemEntry->ItemGuid);

    if (PlayerController->HasbIsCreativeQuickbarEnabled())
    {
        auto OldbIsCreativeQuickbarEnabled = PlayerController->bIsCreativeQuickbarEnabled;
        PlayerController->bIsCreativeQuickbarEnabled = false;
        PlayerController->OnRep_IsCreativeQuickbarEnabled(OldbIsCreativeQuickbarEnabled);
    }
    if (PlayerController->HasbIsCreativeQuickmenuEnabled())
        PlayerController->bIsCreativeQuickmenuEnabled = false;
    if (PlayerController->HasbIsCreativeModeEnabled())
    {
        PlayerController->bIsCreativeModeEnabled = false;
        PlayerController->OnRep_IsCreativeModeEnabled();
    }

    AActor* Actor = GameMode->ChoosePlayerStart(PlayerController);
    if (Actor)
        PlayerController->Pawn->K2_TeleportTo(Actor->K2_GetActorLocation(), Actor->K2_GetActorRotation());

    PlayerController->CreativePlotLinkedVolume = PlayerController->GetCurrentVolume();
    PlayerController->OnRep_CreativePlotLinkedVolume();
}

inline std::string CleanupString(std::string& s)
{
    if (s.rfind("Schematic:", 0) == 0)
    {
        s.erase(0, 10);
    }
    return s;
}
// i think this is some stw shit  i wont touch it but intresting
#if 0
static void TryWeaponUpgrade(AFortPlayerControllerAthena* PC, uint8 InteractionByte)
{
    if (!PC || !PC->Pawn || !PC->WorldInventory)
        return;

    auto InteractingPawn = (AFortPlayerPawnAthena*)PC->Pawn;
    if (!InteractingPawn->CurrentWeapon)
        return;

    static auto UT = FindObject<UDataTable>(L"/Game/Items/Datatables/AthenaWumbaData.AthenaWumbaData");
    if (!UT)
        return;

    auto HeldWeapon = (AFortWeapon*)InteractingPawn->CurrentWeapon;
    auto HeldDef = (const UFortItemDefinition*)HeldWeapon->WeaponData;
    if (!HeldDef)
        return;

    bool bIsSidegrading = (InteractionByte == 1);
    uint8 Direction = bIsSidegrading ? 2 : 1;

    struct FUpgradeRow
    {
        uint8 Base[8];
        const UFortItemDefinition* CurrentWeaponDef;
        const UFortItemDefinition* UpgradedWeaponDef;
        uint8 WoodCost;
        uint8 MetalCost;
        uint8 BrickCost;
        uint8 Direction;
    };

    FUpgradeRow* Row = nullptr;
    int rows = 0;
    int defMatches = 0;
    for (auto& [Key, Val] : UT->RowMap)
    {
        auto R = (FUpgradeRow*)Val;
        if (!R)
            continue;
        rows++;
        if (R->CurrentWeaponDef == HeldDef)
        {
            defMatches++;
            if (R->Direction == Direction)
            {
                Row = R;
                break;
            }
        }
    }

    BORON_LOG("[Boron][Wumba] interact=%d dir=%d held=[%s] rows=%d defMatches=%d row=%p\n",
           (int)InteractionByte, (int)Direction, HeldDef->Name.ToString().c_str(), rows, defMatches, (void*)Row);

    if (!Row || !Row->UpgradedWeaponDef)
        return;

    BORON_LOG("[Boron][Wumba] upgrading [%s] -> [%s]\n", HeldDef->Name.ToString().c_str(), Row->UpgradedWeaponDef->Name.ToString().c_str());

    int WoodToRemove = VersionInfo.FortniteVersion < 12 ? -50 : 0;
    int StoneToRemove = VersionInfo.FortniteVersion < 12 ? 350 : 400;
    int MetalToRemove = VersionInfo.FortniteVersion < 12 ? 150 : 200;

    int WoodCost = (int)Row->WoodCost * 50 - WoodToRemove;
    int StoneCost = (int)Row->BrickCost * 50 - StoneToRemove;
    int MetalCost = (int)Row->MetalCost * 50 - MetalToRemove;

    if (bIsSidegrading)
    {
        WoodCost = 20;
        StoneCost = 20;
        MetalCost = 20;
    }

    if (WoodCost < 0) WoodCost = 0;
    if (StoneCost < 0) StoneCost = 0;
    if (MetalCost < 0) MetalCost = 0;

    static auto Wood = FindObject<UFortItemDefinition>(L"/Game/Items/ResourcePickups/WoodItemData.WoodItemData");
    static auto Stone = FindObject<UFortItemDefinition>(L"/Game/Items/ResourcePickups/StoneItemData.StoneItemData");
    static auto Metal = FindObject<UFortItemDefinition>(L"/Game/Items/ResourcePickups/MetalItemData.MetalItemData");

    auto& Entries = PC->WorldInventory->Inventory.ReplicatedEntries;
    auto Deduct = [&](const UFortItemDefinition* MatDef, int Amount)
    {
        if (!MatDef || Amount <= 0)
            return;
        auto E = Entries.Search([&](FFortItemEntry& En) { return En.ItemDefinition == MatDef; }, FFortItemEntry::Size());
        if (!E)
            return;

        int NewCount = E->Count - Amount;
        if (NewCount <= 0)
        {
            FGuid MatGuid = E->ItemGuid;
            PC->WorldInventory->Remove(MatGuid);
        }
        else
        {
            E->Count = NewCount;
            PC->WorldInventory->UpdateEntry(*E);
        }
    };
    auto MatCount = [&](const UFortItemDefinition* MatDef) -> int
    {
        if (!MatDef)
            return 0;
        auto E = Entries.Search([&](FFortItemEntry& En) { return En.ItemDefinition == MatDef; }, FFortItemEntry::Size());
        return E ? E->Count : 0;
    };

    if (MatCount((const UFortItemDefinition*)Wood) < WoodCost || MatCount((const UFortItemDefinition*)Stone) < StoneCost ||
        MatCount((const UFortItemDefinition*)Metal) < MetalCost)
    {
        BORON_LOG("[Boron][Wumba] not enough mats (need w=%d s=%d m=%d)\n", WoodCost, StoneCost, MetalCost);
        return;
    }

    auto UpgradedDef = Row->UpgradedWeaponDef;

    auto IE = Entries.Search([&](FFortItemEntry& En) { return En.ItemDefinition == HeldDef; }, FFortItemEntry::Size());
    if (!IE)
        return;

    int LoadedAmmo = IE->LoadedAmmo;
    FGuid OldGuid = IE->ItemGuid;

    Deduct((const UFortItemDefinition*)Wood, WoodCost);
    Deduct((const UFortItemDefinition*)Stone, StoneCost);
    Deduct((const UFortItemDefinition*)Metal, MetalCost);

    PC->WorldInventory->Remove(OldGuid);
    PC->WorldInventory->GiveItem(UpgradedDef, 1, LoadedAmmo);

    BORON_LOG("[Boron][Wumba] upgrade done (cost w=%d s=%d m=%d)\n", WoodCost, StoneCost, MetalCost);
}
#endif

void AFortPlayerControllerAthena::ServerCraftSchematic(UObject* Context, FFrame& Stack)
{
    FString ItemId;
    int32 PostCraftSlot;
    int32 CraftAmount = 1;
    uint8 RequestedTier = 0;
    bool bIsQuickCrafted;
    Stack.StepCompiledIn(&ItemId);
    Stack.StepCompiledIn(&PostCraftSlot);
    if (VersionInfo.FortniteVersion >= 16.0 && VersionInfo.FortniteVersion < 17.0)
    {
        Stack.StepCompiledIn(&CraftAmount);
        Stack.StepCompiledIn(&RequestedTier);
    }
    Stack.StepCompiledIn(&bIsQuickCrafted);
    Stack.IncrementCode();

    auto PlayerController = (AFortPlayerControllerAthena*)Context;
    auto SchematicStr = ItemId.ToString();
    std::string SchematicStdStr = SchematicStr.c_str();

    printf("CraftShit: ItemId='%s'\n", SchematicStdStr.c_str());

    auto CleanedSchematic = CleanupString(SchematicStdStr);

    printf("clean schematic broo: '%s'\n", CleanedSchematic.c_str());

    auto Schematic = TUObjectArray::FindObject<UFortSchematicItemDefinition>(CleanedSchematic.c_str());
    if (Schematic)
    {
        printf("schematic found : %s\n", Schematic->Name.ToString().c_str());

        auto ResultItemDef = Schematic->GetResultWorldItemDefinition();

        printf("item: %s\n", ResultItemDef->Name.ToString().c_str());

        if (ResultItemDef)
        {

            auto subbed = Schematic->MaxLevel - Schematic->MinLevel;

            if (subbed <= -1)
                subbed = 0;
            else
            {
                auto calc = (int)(((float)rand() / 32767) * (float)(subbed + 1));
                if (calc <= subbed)
                    subbed = calc;
            }

            auto NewEntry = AFortInventory::MakeItemEntry(ResultItemDef, Schematic->GetQuantityProduced(), subbed + Schematic->MinLevel);

            PlayerController->InternalPickup(NewEntry);
            free(NewEntry);

            if (Schematic->CraftingRecipe.DataTable)
            {
                auto FoundRecipe = Schematic->CraftingRecipe.DataTable->RowMap.Search([&](FName& Key, uint8_t*& Value) { return Key == Schematic->CraftingRecipe.RowName; });

                if (!FoundRecipe)
                {
                    printf("[Crafting] Failed to find recipe!\n");
                    return;
                }

                auto Recipe = *(FRecipe**)FoundRecipe;
                auto CostCount = Recipe->RecipeCosts.Num();

                printf("num costs: %d\n", CostCount);

                for (int i = 0; i < Recipe->RecipeCosts.Num(); i++)
                {
                    auto& Cost = Recipe->RecipeCosts.Get(i, FFortItemQuantityPair::Size());

                    auto ItemDef = Cost.ItemDefinition.Get();

                    auto itemEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& Entry) { return Entry.ItemDefinition == ItemDef; }, FFortItemEntry::Size());
                    auto ItemP = PlayerController->WorldInventory->Inventory.ItemInstances.Search([&](UFortWorldItem*& Item) { return Item->ItemEntry.ItemDefinition == ItemDef; });

                    if (itemEntry)
                    {
                        auto Item = *ItemP;

                        itemEntry->Count -= Cost.Quantity;

                        if (itemEntry->Count <= 0)
                            PlayerController->WorldInventory->Remove(itemEntry->ItemGuid);
                        else
                        {
                            Item->ItemEntry.Count = itemEntry->Count;
                            PlayerController->WorldInventory->UpdateEntry(*itemEntry);
                            Item->ItemEntry.bIsDirty = true;
                        }
                    }
                }
            }

            if (Schematic->HasCraftingRequirements() && Schematic->CraftingRequirements.DataTable)
            {
                auto FoundRequirements = Schematic->CraftingRequirements.DataTable->RowMap.Search([&](FName& Key, uint8_t*& Value) { return Key == Schematic->CraftingRequirements.RowName; });

                if (!FoundRequirements)
                {
                    printf("[Crafting] Failed to find requirements!\n");
                    return;
                }

                auto Reqirements = *(FSchematicRequirements**)FoundRequirements;
                auto CostCount = Reqirements->Requirements.Num();

                printf("num requirements: %d\n", CostCount);

                for (int i = 0; i < Reqirements->Requirements.Num(); i++)
                {
                    auto& Requirement = Reqirements->Requirements.Get(i, FSchematicRequirement::Size());
                    auto ItemDef = Requirement.ItemDefinition;

                    auto itemEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& Entry) { return Entry.ItemDefinition == ItemDef; }, FFortItemEntry::Size());
                    auto ItemP = PlayerController->WorldInventory->Inventory.ItemInstances.Search([&](UFortWorldItem*& Item) { return Item->ItemEntry.ItemDefinition == ItemDef; });

                    if (itemEntry)
                    {
                        auto Item = *ItemP;

                        itemEntry->Count -= Requirement.Count;

                        if (itemEntry->Count <= 0)
                            PlayerController->WorldInventory->Remove(itemEntry->ItemGuid);
                        else
                        {
                            Item->ItemEntry.Count = itemEntry->Count;
                            PlayerController->WorldInventory->UpdateEntry(*itemEntry);
                            Item->ItemEntry.bIsDirty = true;
                        }
                    }
                }
            }
        }
    }
}

void AFortPlayerControllerAthena::ServerGiveCreativeItem(UObject* Context, FFrame& Stack)
{
    auto CreativeItem = (FFortItemEntry*)malloc(FFortItemEntry::Size());
    memset(CreativeItem, 0, FFortItemEntry::Size());
    FGuid ItemToRemoveGuid{};
    Stack.StepCompiledIn(CreativeItem);
    Stack.StepCompiledIn(&ItemToRemoveGuid);
    Stack.IncrementCode();
    auto PlayerController = (AFortPlayerControllerAthena*)Context;

    if (auto WeaponDef = CreativeItem->ItemDefinition->Cast<UFortWeaponItemDefinition>())
        CreativeItem->LoadedAmmo = AFortInventory::GetStats(WeaponDef)->ClipSize;

    PlayerController->InternalPickup(CreativeItem);

    if (GameRuleConfig::bCreativeExtraAmmo && PlayerController->WorldInventory)
    {
        if (auto RangedDef = CreativeItem->ItemDefinition->Cast<UFortWeaponRangedItemDefinition>())
        {
            static auto AmmoDataOffset = RangedDef->GetOffset("AmmoData");

            if (AmmoDataOffset != -1)
            {
                auto& AmmoSoft = GetFromOffset<TSoftObjectPtr<UFortItemDefinition>>(RangedDef, AmmoDataOffset);
                auto AmmoDef = AmmoSoft.Get();

                if (AmmoDef && AmmoDef != (UFortItemDefinition*)RangedDef)
                {
                    auto Stats = AFortInventory::GetStats(RangedDef);
                    int AmmoCount = Stats && Stats->ClipSize > 0 ? Stats->ClipSize * 5 : 30;

                    PlayerController->WorldInventory->GiveItem(AmmoDef, AmmoCount);
                }
            }
        }
    }

    free(CreativeItem);
}

void AFortPlayerControllerAthena::ServerRequestSeatChange_(UObject* Context, FFrame& Stack)
{
    int TargetSeatIndex;

    Stack.StepCompiledIn(&TargetSeatIndex);
    Stack.IncrementCode();
    auto PlayerController = (AFortPlayerControllerAthena*)Context;

    auto Pawn = PlayerController->Pawn;

    static auto GetVehicleFunc = Pawn->GetFunction("GetVehicleActor");
    if (!GetVehicleFunc)
        GetVehicleFunc = Pawn->GetFunction("GetVehicle");
    auto Vehicle = Pawn->Call<AActor*>(GetVehicleFunc);

    if (!Vehicle && Pawn->IsA<AFortCharacterVehicle>())
        Vehicle = Pawn;

    if (!Vehicle)
        return callOG(PlayerController, Stack.GetCurrentNativeFunction(), ServerRequestSeatChange, TargetSeatIndex);

    UFortVehicleSeatWeaponComponent* SeatWeaponComponent = (UFortVehicleSeatWeaponComponent*)Vehicle->GetComponentByClass(UFortVehicleSeatWeaponComponent::StaticClass());
    if (!SeatWeaponComponent)
        return callOG(PlayerController, Stack.GetCurrentNativeFunction(), ServerRequestSeatChange, TargetSeatIndex);

    UFortVehicleSeatComponent* SeatComponent = (UFortVehicleSeatComponent*)Vehicle->GetComponentByClass(UFortVehicleSeatComponent::StaticClass());

    auto SeatIdx = SeatComponent->FindSeatIndex(PlayerController->MyFortPawn);

    UFortWeaponItemDefinition* OldWeapon = nullptr;
    UFortWeaponItemDefinition* NewWeapon = nullptr;
    if (SeatWeaponComponent)
    {
        for (int i = 0; i < SeatWeaponComponent->WeaponSeatDefinitions.Num(); i++)
        {
            auto& WeaponDefinition = SeatWeaponComponent->WeaponSeatDefinitions.Get(i, FWeaponSeatDefinition::Size());

            if (WeaponDefinition.SeatIndex != SeatIdx)
                continue;

            OldWeapon = WeaponDefinition.VehicleWeapon;
            break;
        }

        if (OldWeapon)
        {
            auto ItemEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry) { return entry.ItemDefinition == OldWeapon; }, FFortItemEntry::Size());

            if (ItemEntry)
                PlayerController->WorldInventory->Remove(ItemEntry->ItemGuid);
        }

        for (int i = 0; i < SeatWeaponComponent->WeaponSeatDefinitions.Num(); i++)
        {
            auto& WeaponDefinition = SeatWeaponComponent->WeaponSeatDefinitions.Get(i, FWeaponSeatDefinition::Size());

            if (WeaponDefinition.SeatIndex != TargetSeatIndex)
                continue;

            NewWeapon = WeaponDefinition.VehicleWeapon;
            break;
        }
    }

    callOG(PlayerController, Stack.GetCurrentNativeFunction(), ServerRequestSeatChange, TargetSeatIndex);

    if (OldWeapon && !NewWeapon)
    {
        auto LastItem = Pawn->HasPreviousWeapon() ? (AFortWeapon*)Pawn->PreviousWeapon : nullptr;

        if (LastItem)
        {
            PlayerController->ServerExecuteInventoryItem(LastItem->ItemEntryGuid);
            PlayerController->ClientEquipItem(LastItem->ItemEntryGuid, true);
        }
        else
        {
            auto pickaxeEntry =
                PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([](FFortItemEntry& entry) { return entry.ItemDefinition->IsA<UFortWeaponMeleeItemDefinition>(); }, FFortItemEntry::Size());

            if (pickaxeEntry)
            {
                PlayerController->ServerExecuteInventoryItem(pickaxeEntry->ItemGuid);
                PlayerController->ClientEquipItem(pickaxeEntry->ItemGuid, true);
            }
        }
    }

    if (NewWeapon)
    {
        auto NewItem = PlayerController->WorldInventory->GiveItem(NewWeapon, 1, AFortInventory::GetStats(NewWeapon)->ClipSize);
        auto ItemEntry = PlayerController->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry) { return entry.ItemDefinition == NewWeapon; }, FFortItemEntry::Size());
        auto CurrentWeapon = Pawn->CurrentWeapon;

        PlayerController->ServerExecuteInventoryItem(ItemEntry->ItemGuid);
        PlayerController->ClientEquipItem(ItemEntry->ItemGuid, true);
        if (Pawn->HasPreviousWeapon())
            Pawn->PreviousWeapon = CurrentWeapon;

        auto Weapon = (AFortWeapon*)Pawn->CurrentWeapon;

        if (Weapon)
        {
            printf("[Vehicles] Setting up MountedWeaponInfoRepped\n");
            auto RepWeaponInfo = (FMountedWeaponInfoRepped*)malloc(FMountedWeaponInfoRepped::Size());

            if (RepWeaponInfo->HasHostVehicleCached())
            {
                RepWeaponInfo->HostVehicleCached.ObjectPointer = Vehicle;
                RepWeaponInfo->HostVehicleCached.InterfacePointer = Vehicle->GetInterface(IFortVehicleInterface::StaticClass());
            }
            else
                RepWeaponInfo->HostVehicleCachedActor = Vehicle;
            RepWeaponInfo->HostVehicleSeatIndexCached = SeatIdx;

            static auto DualClass = FindClass("FortWeaponRangedDualForVehicle");

            if (Weapon->IsA(DualClass))
            {
                static auto MountedWeaponInfoReppedOff = Weapon->GetOffset("MountedWeaponInfoRepped");
                static auto OnRep_MountedWeaponInfoRepped = Weapon->GetFunction("OnRep_MountedWeaponInfoRepped");
                *(FMountedWeaponInfoRepped*)(__int64(Weapon) + MountedWeaponInfoReppedOff) = *RepWeaponInfo;
                Weapon->Call(OnRep_MountedWeaponInfoRepped);
            }
            else
            {
                static auto MountedWeaponInfoReppedOff = Weapon->GetOffset("MountedWeaponInfoRepped");
                static auto OnRep_MountedWeaponInfoRepped = Weapon->GetFunction("OnRep_MountedWeaponInfoRepped");
                *(FMountedWeaponInfoRepped*)(__int64(Weapon) + MountedWeaponInfoReppedOff) = *RepWeaponInfo;
                Weapon->Call(OnRep_MountedWeaponInfoRepped);
            }

            free(RepWeaponInfo);
        }
    }
}

void AFortPlayerControllerAthena::ServerLoadingScreenDropped_(UObject* Context, FFrame& Stack)
{
    Stack.IncrementCode();
    auto PlayerController = (AFortPlayerControllerAthena*)Context;

    if (!bAnyLoadingScreenDropped)
        BORON_LOG("[Boron][ForceStart] ServerLoadingScreenDropped from %p\n", (void*)PlayerController);
    bAnyLoadingScreenDropped = true;

    callOG(PlayerController, Stack.GetCurrentNativeFunction(), ServerLoadingScreenDropped);
}

void AFortPlayerControllerAthena::ServerCreativeSetFlightSpeedIndex(UObject* Context, FFrame& Stack)
{
    int32 Index_0;

    Stack.StepCompiledIn(&Index_0);
    Stack.IncrementCode();
    auto PlayerController = (AFortPlayerControllerAthena*)Context;

    auto bIsFlyingPossible = PlayerController->Validation_IsFlyingPossible();

    if (PlayerController->Validation_IsFlyingPossible__Ptr && !bIsFlyingPossible)
        return;

    PlayerController->FlyingModifierIndex = Index_0;
    PlayerController->OnRep_FlyingModifierIndex();
}

void AFortPlayerControllerAthena::ServerCreativeSetFlightSprint(UObject* Context, FFrame& Stack)
{
    bool bSprint;

    Stack.StepCompiledIn(&bSprint);
    Stack.IncrementCode();
    auto PlayerController = (AFortPlayerControllerAthena*)Context;

    PlayerController->bIsFlightSprinting = bSprint;
    PlayerController->OnRep_IsFlightSprinting();
}

struct FIndicatedActorData
{
    // doesnt matter rn
    uint8_t Padding[0x150];
};

void AddActorsToIndicatedList(UObject* Context, FFrame& Stack)
{
    AFortPlayerControllerAthena* InstigatingController;
    bool bAddAsUnique;
    bool bAllowOwningPlayer;
    bool bReplaceExistingEntry;
    bool bRefreshExistingEntry;

    Stack.StepCompiledIn(&InstigatingController);
    auto& IndicatedActors = Stack.StepCompiledInRef<TArray<AActor*>>();
    auto& IndicatedActorData = Stack.StepCompiledInRef<FIndicatedActorData>();
    Stack.StepCompiledIn(&bAddAsUnique);
    Stack.StepCompiledIn(&bAllowOwningPlayer);
    Stack.StepCompiledIn(&bReplaceExistingEntry);
    Stack.StepCompiledIn(&bRefreshExistingEntry);
    Stack.IncrementCode();

    printf("AddActorsToIndicatedList\n");
    for (auto& IndicatedActor : IndicatedActors)
    {
        printf("Indicate the frickin %s\n", IndicatedActor->Name.ToString().c_str());
    }
}

void AFortPlayerControllerAthena::ServerAwardVehicleTrickPoints_(UObject* Context, FFrame& Stack)
{
    int32 InPoints;
    int32 InAirTimeX1000;
    int32 NumberOfTricks = 0;
    float AirDistance = 0.f;
    float AirHeight = 0.f;

    Stack.StepCompiledIn(&InPoints);
    Stack.StepCompiledIn(&InAirTimeX1000);
    Stack.StepCompiledIn(&NumberOfTricks);
    Stack.StepCompiledIn(&AirDistance);
    Stack.StepCompiledIn(&AirHeight);
    auto PlayerController = (AFortPlayerControllerAthena*)Context;

    callOG(PlayerController, Stack.GetCurrentNativeFunction(), ServerAwardVehicleTrickPoints, InPoints, InAirTimeX1000, NumberOfTricks, AirDistance, AirHeight);

    FGameplayTagContainer TargetTags{};

    auto Interface = (IGameplayTagAssetInterface*)PlayerController->Pawn->GetInterface(IGameplayTagAssetInterface::StaticClass());
    if (Interface)
    {
        auto GetOwnedGameplayTags = (void (*)(IGameplayTagAssetInterface*, FGameplayTagContainer*))Interface->Vft[0x2];
        GetOwnedGameplayTags(Interface, &TargetTags);
        // Interface->GetOwnedGameplayTags(&TargetTags);
    }

    static auto GetVehicleFunc = PlayerController->Pawn->GetFunction("GetVehicleActor");
    if (!GetVehicleFunc)
        GetVehicleFunc = PlayerController->Pawn->GetFunction("GetVehicle");
    auto Vehicle = PlayerController->Pawn->Call<AActor*>(GetVehicleFunc);

    auto VehicleInterface = (IGameplayTagAssetInterface*)Vehicle->GetInterface(IGameplayTagAssetInterface::StaticClass());
    if (VehicleInterface)
    {
        auto GetOwnedGameplayTags = (void (*)(IGameplayTagAssetInterface*, FGameplayTagContainer*))VehicleInterface->Vft[0x2];
        GetOwnedGameplayTags(VehicleInterface, &TargetTags);
        // Interface->GetOwnedGameplayTags(&TargetTags);
    }

    auto RealAirTime = (float)InAirTimeX1000 * 0.001f;
    PlayerController->GetQuestManager(1)->SendStatEvent(PlayerController, EFortQuestObjectiveStatEvent::GetEarnVehicleTrickPoints(), InPoints, false, PlayerController, TargetTags);
    PlayerController->GetQuestManager(1)->SendStatEvent(PlayerController, EFortQuestObjectiveStatEvent::GetVehicleAirTime(), (int)RealAirTime, false, PlayerController, TargetTags);

    TargetTags.GameplayTags.Free();
    TargetTags.ParentTags.Free();
}

void ServerRestartPlayer_(AFortPlayerControllerAthena* _this)
{
    if (_this->Pawn)
        _this->UnPossess(_this->Pawn);

    auto GameMode = (AFortGameModeAthena*)UWorld::GetWorld()->AuthorityGameMode;

    GameMode->RestartPlayer(_this);
}

void AFortPlayerControllerAthena::ServerOnMaterialSelection(UObject* Context, FFrame& Stack)
{
    EFortResourceType NewResourceType;
    uint8 NewResourceLevel;

    Stack.StepCompiledIn(&NewResourceType);
    Stack.StepCompiledIn(&NewResourceLevel);
    Stack.IncrementCode();
    auto PlayerController = (AFortPlayerControllerAthena*)Context;

    PlayerController->CurrentResourceType = NewResourceType;
    PlayerController->CurrentResourceLevel = NewResourceLevel;
}

struct FAthenaQuickChatLeafEntry
{
public:
    USCRIPTSTRUCT_COMMON_MEMBERS(FAthenaQuickChatLeafEntry);

    DEFINE_STRUCT_PROP(TeamCommType, uint8_t);
    DEFINE_STRUCT_PROP(EmojiItemDefinition, UFortItemDefinition*);
};

class UAthenaQuickChatBank : public UObject
{
public:
    UCLASS_COMMON_MEMBERS(UAthenaQuickChatBank);

    DEFINE_PROP(ChatOptions, TArray<FAthenaQuickChatLeafEntry>);
};

struct FAthenaQuickChatActiveEntry
{
public:
    USCRIPTSTRUCT_COMMON_MEMBERS(FAthenaQuickChatActiveEntry);
    uint8_t Pad[0x20];

    DEFINE_STRUCT_PROP(Index, int8);
    DEFINE_STRUCT_PROP(Bank, TWeakObjectPtr<UAthenaQuickChatBank>);
};

void AFortPlayerControllerAthena::ServerPlaySquadQuickChatMessage(UObject* Context, FFrame& Stack)
{
    auto& ChatEntry = Stack.StepCompiledInRef<FAthenaQuickChatActiveEntry>();
    auto& SenderID = Stack.StepCompiledInRef<FUniqueNetIdRepl>();
    Stack.IncrementCode();
    auto PlayerController = (AFortPlayerControllerAthena*)Context;

    auto Bank = ChatEntry.Bank.Get();

    if (!Bank)
        return;

    if (!Bank->ChatOptions.IsValidIndex(ChatEntry.Index))
        return;

    auto& ChatOption = Bank->ChatOptions.Get(ChatEntry.Index, FAthenaQuickChatLeafEntry::Size());

    auto PlayerState = (AFortPlayerStateAthena*)PlayerController->PlayerState;

    PlayerState->TeamMemberState = ChatOption.TeamCommType;
    PlayerState->ReplicatedTeamMemberState = ChatOption.TeamCommType;

    PlayerController->ServerPlayEmoteItem(ChatOption.EmojiItemDefinition, 0);

    PlayerState->OnRep_ReplicatedTeamMemberState();
}

void AFortPlayerControllerAthena::PostLoadHook()
{
    if (VersionInfo.FortniteVersion >= 27)
    {
        CanPlaceBuildableClassInStructuralGrid_ = FindCanPlaceBuildableClassInStructuralGrid();
        // InitializeBuildingActor_ = FindInitializeBuildingActor();
        // PostInitializeSpawnedBuildingActor_ = FindPostInitializeSpawnedBuildingActor();
    }
    CantBuild_ = FindCantBuild();
    if (!CantBuild_)
        printf("[Boron][Build] CantBuild not found - placement validation skipped\n");
    ReplaceBuildingActor_ = FindReplaceBuildingActor(); // pre-cache building offsets
    RemoveFromAlivePlayers_ = FindRemoveFromAlivePlayers();
    GiveAbilityAndActivateOnce = FindGiveAbilityAndActivateOnce();
    if (!GiveAbilityAndActivateOnce && Offsets::Is3300())
        GiveAbilityAndActivateOnce = Memcury::PE::GetModuleBase() + Offsets::Cl3300(0x805A6D0);
    if (!GiveAbilityAndActivateOnce && Offsets::FortniteCL == 39768313)
        GiveAbilityAndActivateOnce = Memcury::PE::GetModuleBase() + 0xA57A5CC;
    if (!GiveAbilityAndActivateOnce && Offsets::FortniteCL == 41753727)
        GiveAbilityAndActivateOnce = Memcury::PE::GetModuleBase() + 0xB40C664;
    if (!GiveAbilityAndActivateOnce && Offsets::FortniteCL == 41588354)
        GiveAbilityAndActivateOnce = Memcury::PE::GetModuleBase() + 0xAAB274C;
    CanAffordToPlaceBuildableClass_ = FindCanAffordToPlaceBuildableClass();
    PayBuildableClassPlacementCost_ = FindPayBuildableClassPlacementCost();
    InitializePlayerGameplayAbilities_ = FindInitializePlayerGameplayAbilities();

    auto DefaultFortPC = DefaultObjImpl("FortPlayerController");

    Hooking::Hook(FindGetPlayerViewPoint(), GetPlayerViewPoint, GetPlayerViewPointOG);
    // they only stripped it on athena for some reason
    // auto ServerAcknowledgePossessionIdx = GetDefaultObj()->GetFunction("ServerAcknowledgePossession")->GetVTableIndex();
    // Hooking::Hook<AFortPlayerControllerAthena>(ServerAcknowledgePossessionIdx, DefaultFortPC->Vft[ServerAcknowledgePossessionIdx]);

    if (VersionInfo.FortniteVersion >= 11)
    {
        auto ServerRestartPlayerIdx = GetDefaultObj()->GetFunction("ServerRestartPlayer")->GetVTableIndex();
        auto DefaultFortPCZone = DefaultObjImpl("FortPlayerControllerZone");
        Hooking::Hook<AFortPlayerControllerAthena>(ServerRestartPlayerIdx, DefaultFortPCZone->Vft[ServerRestartPlayerIdx]);

        if (VersionInfo.FortniteVersion >= 15 && VersionInfo.FortniteVersion < 16)
            Hooking::Hook(uint64_t(DefaultObjImpl("PlayerController")->Vft[ServerRestartPlayerIdx]), ServerRestartPlayer_);
    }

    auto ServerSuicideIdx = GetDefaultObj()->GetFunction("ServerSuicide")->GetVTableIndex();
    auto DefaultFortPCZone = DefaultObjImpl("FortPlayerControllerZone");
    Hooking::Hook<AFortPlayerControllerAthena>(ServerSuicideIdx, DefaultFortPCZone->Vft[ServerSuicideIdx]);

    // if (VersionInfo.FortniteVersion >= 11)
    //{
    if (VersionInfo.FortniteVersion < 11)
        ServerAttemptAircraftJumpVft = GetDefaultObj()->GetFunction("ServerAttemptAircraftJump")->GetVTableIndex();

    auto ServerAttemptAircraftJumpPC = GetDefaultObj()->GetFunction("ServerAttemptAircraftJump");
    if (!ServerAttemptAircraftJumpPC)
        Hooking::ExecHook(DefaultObjImpl("FortControllerComponent_Aircraft")->GetFunction("ServerAttemptAircraftJump"), ServerAttemptAircraftJump_, ServerAttemptAircraftJump_OG);
    else
        Hooking::ExecHook(ServerAttemptAircraftJumpPC, ServerAttemptAircraftJump_, ServerAttemptAircraftJump_OG);

    if (VersionInfo.FortniteVersion >= 15 && VersionInfo.FortniteVersion < 18 && ServerAttemptAircraftJumpPC)
    {
        if (auto AircraftCompDefault = DefaultObjImpl("FortControllerComponent_Aircraft"))
            Hooking::ExecHook(AircraftCompDefault->GetFunction("ServerAttemptAircraftJump"), ServerAttemptAircraftJump_);
    }
    //}

    auto sapFn = GetDefaultObj()->GetFunction("ServerAcknowledgePossession");
    if (VersionInfo.EngineVersion >= 5.4)
    {
        auto sapIdx = sapFn->GetVTableIndex();
        BORON_LOG("[Boron][Pawn] ServerAcknowledgePossession: idx=%u athenaVft=%p (vtable swap)\n",
               sapIdx, (sapIdx != (uint32_t)-1) ? GetDefaultObj()->Vft[sapIdx] : nullptr);
        if (VersionInfo.FortniteVersion >= 33)
        {
            auto Base = Memcury::PE::GetModuleBase();
            auto Vft = GetDefaultObj()->Vft;
            BORON_LOG("[Boron][VtDiag] AthenaPC vtable rva=0x%llX\n", (unsigned long long)((uint64)Vft - Base));
            for (uint32 Off : { 0x9a8u, 0x9b0u, 0xa60u, 0x12b0u, 0x12b8u })
            {
                auto Fn = (uint8*)Vft[Off / 8];
                BORON_LOG("[Boron][VtDiag]   +0x%X -> rva 0x%llX bytes %02X %02X %02X %02X\n", Off, (unsigned long long)((uint64)Fn - Base), Fn[0], Fn[1], Fn[2], Fn[3]);
            }
        }
        if (sapIdx != (uint32_t)-1)
            Hooking::Hook<AFortPlayerControllerAthena>(sapIdx, ServerAcknowledgePossession_Native, ServerAcknowledgePossession_NativeOG);
    }
    else
        Hooking::ExecHook(sapFn, ServerAcknowledgePossession);
    Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerExecuteInventoryItem"), ServerExecuteInventoryItem_, ServerExecuteInventoryItem_OG);
    Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerExecuteInventoryWeapon"), ServerExecuteInventoryWeapon); // S9 shenanigans

    // same as serveracknowledgepossession
    auto ServerReturnToMainMenuIdx = GetDefaultObj()->GetFunction("ServerReturnToMainMenu")->GetVTableIndex();
    Hooking::Hook<AFortPlayerControllerAthena>(ServerReturnToMainMenuIdx, DefaultFortPC->Vft[ServerReturnToMainMenuIdx]);

    // if (VersionInfo.FortniteVersion != 1.72 && VersionInfo.FortniteVersion != 1.8)
    {
        Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerCreateBuildingActor"), ServerCreateBuildingActor);
        Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerBeginEditingBuildingActor"), ServerBeginEditingBuildingActor);
        Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerEditBuildingActor"), ServerEditBuildingActor);
        Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerEndEditingBuildingActor"), ServerEndEditingBuildingActor);
        Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerRepairBuildingActor"), ServerRepairBuildingActor);
    }
    auto ServerAttemptInventoryDropFn = GetDefaultObj()->GetFunction("ServerAttemptInventoryDrop");
    if (ServerAttemptInventoryDropFn)
        Hooking::ExecHook(ServerAttemptInventoryDropFn, ServerAttemptInventoryDrop);
    else
        Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerSpawnInventoryDrop"), ServerAttemptInventoryDrop);

    Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerPlayEmoteItem"), ServerPlayEmoteItem_);
    Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerPlaySprayItem"), ServerPlayEmoteItem_);

    auto ClientOnPawnDiedAddr =
        FindFunctionCall(L"ClientOnPawnDied", VersionInfo.EngineVersion == 4.16
                                                  ? std::vector<uint8_t>{ 0x48, 0x89, 0x54 }
                                                  : (VersionInfo.FortniteVersion >= 24 && VersionInfo.FortniteVersion < 25 ? std::vector<uint8_t>{ 0x48, 0x8B, 0xC4 } : std::vector<uint8_t>{ 0x48, 0x89, 0x5C }));
    if (VersionInfo.FortniteVersion >= 32 && ClientOnPawnDiedAddr)
        if (auto Owner = FindOwningFunction(ClientOnPawnDiedAddr))
            ClientOnPawnDiedAddr = Owner;
    Hooking::Hook(ClientOnPawnDiedAddr, ClientOnPawnDied, ClientOnPawnDiedOG);

    if (VersionInfo.FortniteVersion >= 16)
        Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerClientIsReadyToRespawn"), ServerClientIsReadyToRespawn);

    if (GameRuleConfig::bEnableCheats)
        Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerCheat"), ServerCheat);

    auto ServerAttemptInteractPC = GetDefaultObj()->GetFunction("ServerAttemptInteract");
    if (!ServerAttemptInteractPC)
    {
        auto InteractCompObj = DefaultObjImpl("FortControllerComponent_Interaction");
        auto ServerAttemptInteractComp = InteractCompObj ? InteractCompObj->GetFunction("ServerAttemptInteract") : nullptr;

        if (VersionInfo.EngineVersion >= 5.4)
            BORON_LOG("[Boron][Interact] hook target=component cdo=%p fn=%p\n", (void*)InteractCompObj, (void*)ServerAttemptInteractComp);

        Hooking::ExecHook(ServerAttemptInteractComp, ServerAttemptInteract_, ServerAttemptInteract_OG);
    }
    else
    {
        if (VersionInfo.EngineVersion >= 5.4)
            BORON_LOG("[Boron][Interact] hook target=playercontroller fn=%p\n", (void*)ServerAttemptInteractPC);

        Hooking::ExecHook(ServerAttemptInteractPC, ServerAttemptInteract_, ServerAttemptInteract_OG);
    }

    if (VersionInfo.EngineVersion >= 5.4)
    {
        auto SetMultiCosmeticFn = GetDefaultObj()->GetFunction("ServerSetMultiProductCosmeticLoadout");

        BORON_LOG("[Boron][Cosmetics] ServerSetMultiProductCosmeticLoadout UFunction=%p\n", (void*)SetMultiCosmeticFn);

        if (SetMultiCosmeticFn)
            Hooking::ExecHook(SetMultiCosmeticFn, ServerSetMultiProductCosmeticLoadout_, ServerSetMultiProductCosmeticLoadout_OG);

        uint64 ProfileLoadoutOverwrite = 0;
        if (Offsets::FortniteCL == 37770125)
            ProfileLoadoutOverwrite = 0x947710c;
        else if (Offsets::FortniteCL == 38202817)
            ProfileLoadoutOverwrite = 0x96774b4;
        else if (Offsets::Is3300())
            ProfileLoadoutOverwrite = Offsets::Cl3300(0x9983C5C);
        else if (Offsets::FortniteCL == 39768313)
            ProfileLoadoutOverwrite = 0xc166c80;
        else if (Offsets::FortniteCL == 41588354)
            ProfileLoadoutOverwrite = 0x4de5da8;

        if (ProfileLoadoutOverwrite)
        {
            Hooking::Patch<uint8_t>(Memcury::PE::GetModuleBase() + ProfileLoadoutOverwrite, 0xC3);
            BORON_LOG("[Boron][Cosmetics] ret-patched profile loadout overwrite at RVA 0x%llX\n", (unsigned long long)ProfileLoadoutOverwrite);
        }
    }

    if (Offsets::FortniteCL == 41588354)
        Hooking::Patch<uint16_t>(Memcury::PE::GetModuleBase() + 0x2FA90DC, 0x10EB);

    Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerDropAllItems"), ServerDropAllItems);

    auto DefaultWeaponComp = DefaultObjImpl("FortWeaponComponent");

    if (VersionInfo.FortniteVersion >= 14.00)
    {
        auto OnUnEquipAddr = FindFunctionCall(L"K2_OnUnEquip", std::vector<uint8_t>{ 0x48, 0x89, 0x5C });
        if (VersionInfo.FortniteVersion >= 32 && OnUnEquipAddr)
            if (auto Owner = FindOwningFunction(OnUnEquipAddr))
                OnUnEquipAddr = Owner;

        Hooking::Hook(OnUnEquipAddr, OnUnEquip, OnUnEquipOG);

        // Hooking::ExecHook(DefaultWeaponComp->GetFunction("OnUnEquip"), OnUnEquip);
    }

    auto DefaultHeldObjComp = DefaultObjImpl("FortHeldObjectComponent");

    if (DefaultHeldObjComp)
    {
        Hooking::ExecHook(DefaultHeldObjComp->GetFunction("PickupHeldObject"), PickupHeldObject);
        Hooking::ExecHook(DefaultHeldObjComp->GetFunction("DropHeldObject"), DropHeldObject);
        Hooking::ExecHook(DefaultHeldObjComp->GetFunction("PlaceHeldObject"), PlaceHeldObject);
        Hooking::ExecHook(DefaultHeldObjComp->GetFunction("ThrowHeldObject"), ThrowHeldObject);
    }

    Hooking::ExecHook(GetDefaultObj()->GetFunction("SpawnToyInstance"), SpawnToyInstance);
    Hooking::Hook(FindEnterAircraft(), EnterAircraft, EnterAircraftOG);

    if (wcsstr(FConfig::Playlist, L"/Game/Athena/Playlists/Creative/Playlist_PlaygroundV2.Playlist_PlaygroundV2")) // on 24.20+ u get killed for going into water without this
        Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerTeleportToPlaygroundLobbyIsland"), ServerTeleportToPlaygroundLobbyIsland);

    Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerCraftSchematic"), ServerCraftSchematic);
    Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerGiveCreativeItem"), ServerGiveCreativeItem);


    Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerRequestSeatChange"), ServerRequestSeatChange_, ServerRequestSeatChange_OG);

    Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerLoadingScreenDropped"), ServerLoadingScreenDropped_, ServerLoadingScreenDropped_OG);

    Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerCreativeSetFlightSpeedIndex"), ServerCreativeSetFlightSpeedIndex);
    Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerCreativeSetFlightSprint"), ServerCreativeSetFlightSprint);
    Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerAwardVehicleTrickPoints"), ServerAwardVehicleTrickPoints_, ServerAwardVehicleTrickPoints_OG);

    auto DefaultIndicatedActorLibrary = DefaultObjImpl("FortIndicatedActorManagementLibrary");

    if (DefaultIndicatedActorLibrary)
        Hooking::ExecHook(DefaultIndicatedActorLibrary->GetFunction("AddActorsToIndicatedList"), AddActorsToIndicatedList);

    Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerOnMaterialSelection"), ServerOnMaterialSelection);
    Hooking::ExecHook(GetDefaultObj()->GetFunction("ServerPlaySquadQuickChatMessage"), ServerPlaySquadQuickChatMessage);
}
