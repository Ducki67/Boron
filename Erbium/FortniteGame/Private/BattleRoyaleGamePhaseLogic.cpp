#include "pch.h"
#include <unordered_map>
#include <vector>
#include "../Public/BattleRoyaleGamePhaseLogic.h"
#include "../Public/FortKismetLibrary.h"
#include "../Public/BuildingSMActor.h"
#include "../../Erbium/Public/Conversation.h"
#include "../../Erbium/Public/Configuration.h"
#include "../../Erbium/Public/GUI.h"
#include "../../Erbium/Public/ZonePlanner.h"

uint64_t SetGamePhase_ = 0;
void UFortGameStateComponent_BattleRoyaleGamePhaseLogic::SetGamePhase(EAthenaGamePhase GamePhase)
{
    auto SetGamePhaseInternal = (void (*)(UFortGameStateComponent_BattleRoyaleGamePhaseLogic*, EAthenaGamePhase))SetGamePhase_;

    if (SetGamePhaseInternal)
        return SetGamePhaseInternal(this, GamePhase);
    else
    {
        static auto GamePhaseOffset = this->GetOffset("GamePhase");
        auto& _GamePhase = *(EAthenaGamePhase*)(__int64(this) + GamePhaseOffset);

        auto OldGamePhase = _GamePhase;
        _GamePhase = GamePhase;
        OnRep_GamePhase(OldGamePhase);
    }
}

void UFortGameStateComponent_BattleRoyaleGamePhaseLogic::SetGamePhaseStep(EAthenaGamePhaseStep GamePhaseStep)
{
    static auto GamePhaseStepOffset = this->GetOffset("GamePhaseStep");
    auto& _GamePhaseStep = *(EAthenaGamePhaseStep*)(__int64(this) + GamePhaseStepOffset);

    _GamePhaseStep = GamePhaseStep;
    HandleGamePhaseStepChanged(GamePhaseStep);
}

void UFortGameStateComponent_BattleRoyaleGamePhaseLogic::HandleMatchHasStarted(AFortGameMode* GameMode)
{
    HandleMatchHasStartedOG(GameMode);
    auto GamePhaseLogic = UFortGameStateComponent_BattleRoyaleGamePhaseLogic::Get(GameMode);

    if (!bSkipWarmup)
    {
        auto Time = (float)UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());
        auto WarmupDuration = 60.f;

        GamePhaseLogic->WarmupCountdownStartTime = Time;
        GamePhaseLogic->WarmupCountdownEndTime = Time + WarmupDuration;
        GamePhaseLogic->WarmupCountdownDuration = 10.f;
        GamePhaseLogic->WarmupEarlyCountdownDuration = WarmupDuration - 10.f;

        GamePhaseLogic->SetGamePhase(EAthenaGamePhase::Warmup);
        GamePhaseLogic->SetGamePhaseStep(EAthenaGamePhaseStep::Warmup);
    }
    else
    {
        printf("[GamePhaseLogic] Skipping warmup\n");
        GamePhaseLogic->StartAircraftPhase();
    }
}

AFortSafeZoneIndicator* UFortGameStateComponent_BattleRoyaleGamePhaseLogic::SetupSafeZoneIndicator()
{
    // thanks heliato

    if (!this->SafeZoneIndicator)
    {
        AFortSafeZoneIndicator* SafeZoneIndicator = UWorld::SpawnActor<AFortSafeZoneIndicator>(SafeZoneIndicatorClass, FVector{});

        if (SafeZoneIndicator)
        {
            auto GameState = (AFortGameStateAthena*)UWorld::GetWorld()->GameState;
            FFortSafeZoneDefinition& SafeZoneDefinition = GameState->MapInfo->SafeZoneDefinition;
            float SafeZoneCount = SafeZoneDefinition.Count.Evaluate();

            auto& Array = SafeZoneIndicator->SafeZonePhases;

            if (Array.IsValid())
                Array.Free();

            const float Time = (float)UGameplayStatics::GetTimeSeconds(GameState);

            for (float i = 0; i < SafeZoneCount; i++)
            {
                auto PhaseInfo = (FFortSafeZonePhaseInfo*)malloc(FFortSafeZonePhaseInfo::Size());
                memset((PBYTE)PhaseInfo, 0, FFortSafeZonePhaseInfo::Size());

                PhaseInfo->Radius = SafeZoneDefinition.Radius.Evaluate(i);
                PhaseInfo->WaitTime = SafeZoneDefinition.WaitTime.Evaluate(i);
                PhaseInfo->ShrinkTime = SafeZoneDefinition.ShrinkTime.Evaluate(i);
                PhaseInfo->PlayerCap = (int)SafeZoneDefinition.PlayerCapSolo.Evaluate(i);

                UDataTableFunctionLibrary::EvaluateCurveTableRow(GameState->AthenaGameDataTable, FName(L"Default.SafeZone.Damage"), i, nullptr, &PhaseInfo->DamageInfo.Damage, FString());
                if (i == 0.f)
                    PhaseInfo->DamageInfo.Damage = 0.01f;
                PhaseInfo->DamageInfo.bPercentageBasedDamage = true;
                PhaseInfo->TimeBetweenStormCapDamage = TimeBetweenStormCapDamage.Evaluate(i);
                PhaseInfo->StormCapDamagePerTick = StormCapDamagePerTick.Evaluate(i);
                PhaseInfo->StormCampingIncrementTimeAfterDelay = StormCampingIncrementTimeAfterDelay.Evaluate(i);
                PhaseInfo->StormCampingInitialDelayTime = StormCampingInitialDelayTime.Evaluate(i);
                PhaseInfo->MegaStormGridCellThickness = (int)SafeZoneDefinition.MegaStormGridCellThickness.Evaluate(i);

                if (FFortSafeZonePhaseInfo::HasUsePOIStormCenter())
                    PhaseInfo->UsePOIStormCenter = false;

                if (SafeZoneLocations.IsValidIndex((int)i))
                    PhaseInfo->Center = SafeZoneLocations[(int)i];
                else
                {
                    PhaseInfo->Center = GameState->MapInfo->GetMapCenter();

                    static int zn = 0;

                    if (Utils::LogBudget(zn, 8, "[Storm] zone index out of range"))
                        BORON_LOG("[Boron][Storm] zone %d out of range (have %d) - using map center\n", (int)i, SafeZoneLocations.Num());
                }

                Array.Add(*PhaseInfo, FFortSafeZonePhaseInfo::Size());
                free(PhaseInfo);

                SafeZoneIndicator->PhaseCount++;
            }

            SafeZoneIndicator->OnRep_PhaseCount();

            SafeZoneIndicator->SafeZoneStartShrinkTime = Time + Array[0].WaitTime;
            SafeZoneIndicator->SafeZoneFinishShrinkTime = SafeZoneIndicator->SafeZoneStartShrinkTime + Array[0].ShrinkTime;

            SafeZoneIndicator->CurrentPhase = 0;
            {
                auto MapCenter = GameState->MapInfo->GetMapCenter();
                BORON_LOG("[Boron][Storm] phases=%d locations=%d mapCenter=(%.0f,%.0f,%.0f)\n", Array.Num(), SafeZoneLocations.Num(), (double)MapCenter.X, (double)MapCenter.Y, (double)MapCenter.Z);
                for (int z = 0; z < Array.Num() && z < 4; z++)
                {
                    auto& Ph = Array.Get(z, FFortSafeZonePhaseInfo::Size());
                    BORON_LOG("[Boron][Storm]   phase %d center=(%.0f,%.0f,%.0f) radius=%.0f wait=%.0f shrink=%.0f dmg=%.3f\n", z, (double)Ph.Center.X, (double)Ph.Center.Y, (double)Ph.Center.Z, (double)Ph.Radius, (double)Ph.WaitTime, (double)Ph.ShrinkTime, (double)Ph.DamageInfo.Damage);
                }
            }
            SafeZoneIndicator->OnRep_CurrentPhase();
        }

        this->SafeZoneIndicator = SafeZoneIndicator;
        OnRep_SafeZoneIndicator();
    }

    return this->SafeZoneIndicator;
}

static bool g_ArenaInjected = false;

static void TickDemonArenaVortex()
{
    if (!g_ArenaInjected)
        return;

    static double Last = 0;
    auto Now = UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());
    if (Now - Last < 0.2)
        return;
    Last = Now;

    static UClass* GAClass = nullptr;
    static UClass* GEClass = nullptr;
    if (!GAClass)
        GAClass = (UClass*)FindObject<UClass>(L"/DemonArenaGameplay/Gameplay/GameplayEffects/GA_InVortex.GA_InVortex_C");
    if (!GEClass)
        GEClass = (UClass*)FindObject<UClass>(L"/DemonArenaGameplay/Gameplay/GameplayEffects/GE_BlockVortex.GE_BlockVortex_C");
    if (!GAClass || !GEClass)
        return;

    for (int i = 0; i < TUObjectArray::Num(); i++)
    {
        auto Ability = (UObject*)TUObjectArray::GetObjectByIndex(i);
        if (!Ability || !Ability->Class || Ability->IsDefaultObject() || !Ability->IsA(GAClass))
            continue;

        static int ActiveOff = Ability->GetOffset("bIsActive");
        if (!*((uint8_t*)Ability + ActiveOff))
            continue;

        static auto AvatarFn = Ability->GetFunction("GetAvatarActorFromActorInfo");
        static auto CancelFn = Ability->GetFunction("K2_CancelAbility");
        if (!AvatarFn || !CancelFn)
            return;

        AActor* Avatar = nullptr;
        Ability->ProcessEvent(AvatarFn, &Avatar);
        auto Pawn = (AFortPlayerPawnAthena*)Avatar;
        if (!Pawn || !Pawn->AbilitySystemComponent)
            continue;

        auto ASC = Pawn->AbilitySystemComponent;
        static auto CountFn = ASC->GetFunction("GetGameplayEffectCount");
        if (!CountFn)
            return;
        struct { UClass* GE; UObject* Instigator; bool bEnforce; uint8_t Pad[3]; int32_t Ret; } Params{ GEClass, nullptr, true, {}, 0 };
        ASC->ProcessEvent(CountFn, &Params);
        if (Params.Ret <= 0)
            continue;

        Ability->ProcessEvent(CancelFn, nullptr);
    }
}

static bool g_ArenaRequested = false;

static uint64_t InjectLevelRva()
{
    switch (Offsets::FortniteCL)
    {
    case 38324112: return 0xCB53684;
    case 38504598: return 0xCB6CD90;
    case 38630093: return 0x10856B8C;
    case 38773622: return 0x1016E530;
    case 39082670: return 0x1002ECDC;
    case 40085084: return 0xF6E29EC;
    case 40567068: return 0xF357F54;
    case 40965447: return 0xF940DA0;
    case 39768313: return 0xFBAAB0C;
    case 41588354: return 0xEF8AC58;
    case 41753727: return 0xF94C31C;
    }
    return 0;
}

static bool IsBattleRoyalePlaylist()
{
    return wcsstr(FConfig::Playlist, L"/BRPlaylists/") && !wcsstr(FConfig::Playlist, L"Showdown") && !wcsstr(FConfig::Playlist, L"Habanero");
}

static UObject* FindDemonArenaManager(int& State)
{
    static auto ManagerClass = FindClass("FortLevelInjectionManager");
    State = UFortGameStateComponent_BattleRoyaleGamePhaseLogic::LootIsland_NotInMatch;
    if (!ManagerClass)
        return nullptr;

    for (int i = 0; i < TUObjectArray::Num(); i++)
    {
        auto Object = (UObject*)TUObjectArray::GetObjectByIndex(i);
        if (!Object || !Object->Class || Object->IsDefaultObject() || !Object->IsA(ManagerClass))
            continue;
        if (!strstr(Object->Class->Name.ToString().c_str(), "DemonArena"))
            continue;

        auto Raw = (uint8_t*)Object;
        if (*(int32_t*)(Raw + 0xC8) != 0)
            State = UFortGameStateComponent_BattleRoyaleGamePhaseLogic::LootIsland_Used;
        else if (Offsets::FortniteCL <= 38773622 ? !Raw[0xE2] : !*(void**)(Raw + 0xB8))
            State = UFortGameStateComponent_BattleRoyaleGamePhaseLogic::LootIsland_Loading;
        else
            State = UFortGameStateComponent_BattleRoyaleGamePhaseLogic::LootIsland_Ready;
        return Object;
    }

    return nullptr;
}

static int InjectDemonArena(const FVector& Center)
{
    int State;
    auto Object = FindDemonArenaManager(State);
    if (State == UFortGameStateComponent_BattleRoyaleGamePhaseLogic::LootIsland_Used)
        g_ArenaRequested = true;
    if (State != UFortGameStateComponent_BattleRoyaleGamePhaseLogic::LootIsland_Ready)
        return State;

    g_ArenaRequested = true;
    FVector Probe = Center;
    Probe.Z = -99999.f;
    auto Ground = UFortKismetLibrary::FindGroundLocationAt(UWorld::GetWorld(), nullptr, Probe, 200000.f, -200000.f, FName(L"FortDynamicMeshPhysics"));
    double GroundZ = (Ground.Z > -90000.f ? (double)Ground.Z : 5000.0) + 850.0;
    alignas(16) double Transform[12] = { 0, 0, 0, 1, (double)Center.X, (double)Center.Y, GroundZ, 0, 1, 1, 1, 0 };
    g_ArenaInjected = true;
    ((void (*)(UObject*, void*))(Memcury::PE::GetModuleBase() + InjectLevelRva()))(Object, Transform);
    BORON_LOG("[Boron][LootIsland] injected at (%.0f,%.0f,%.0f)\n", (double)Center.X, (double)Center.Y, GroundZ);
    return UFortGameStateComponent_BattleRoyaleGamePhaseLogic::LootIsland_Used;
}

bool UFortGameStateComponent_BattleRoyaleGamePhaseLogic::IsLootIslandSupported()
{
    return InjectLevelRva() != 0;
}

static void UpdateLootIslandState()
{
    using Logic = UFortGameStateComponent_BattleRoyaleGamePhaseLogic;
    if (!Logic::IsLootIslandSupported())
        return;

    static double Last = -10;
    auto Now = UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());
    if (Now - Last < 1.0)
        return;
    Last = Now;

    if (g_ArenaRequested)
        Logic::LootIslandState = Logic::LootIsland_Used;
    else if (!IsBattleRoyalePlaylist())
        Logic::LootIslandState = Logic::LootIsland_NotBR;
    else
    {
        int State;
        FindDemonArenaManager(State);
        Logic::LootIslandState = State;
    }
}

int UFortGameStateComponent_BattleRoyaleGamePhaseLogic::SpawnLootIslandNow()
{
    if (!IsLootIslandSupported())
        return LootIsland_NotInMatch;
    if (!IsBattleRoyalePlaylist())
        return LootIslandState = LootIsland_NotBR;
    if (g_ArenaRequested)
        return LootIslandState = LootIsland_Used;

    FVector Center{};
    if (SafeZoneLocations.IsValidIndex(4))
        Center = SafeZoneLocations[4];
    else
    {
        auto GameState = (AFortGameStateAthena*)UWorld::GetWorld()->GameState;
        if (!GameState || !GameState->MapInfo)
            return LootIslandState = LootIsland_Loading;
        Center = GameState->MapInfo->GetMapCenter();
    }

    return LootIslandState = InjectDemonArena(Center);
}

static AFortSafeZoneIndicator* g_GodzillaZone = nullptr;
static bool g_GodzillaRequested = false;
static bool g_GodzillaTransformed = false;
static bool g_GodzillaGateSeen = false;
static FVector g_GodzillaGateLocation{};

struct FGodzillaSpawnParams
{
    UClass* PawnClass;
    uint8 Pad[8];
    FTransform SpawnTransform;
    uint8 CollisionOverride;
    uint8 Pad2[0xF];
};

static UObject* GodzillaGetObj(UObject* Obj, const char* Name)
{
    auto Prop = Obj ? Obj->GetProperty(Name) : nullptr;
    return Prop ? NPCConversation::At<UObject*>(Obj, ReadPropertyOffset(Prop)) : nullptr;
}

static void GodzillaSetObj(UObject* Obj, const char* Name, UObject* Value)
{
    auto Prop = Obj ? Obj->GetProperty(Name) : nullptr;
    if (Prop)
        NPCConversation::At<UObject*>(Obj, ReadPropertyOffset(Prop)) = Value;
}

static void GodzillaSpawnPawn(UObject* Context, FFrame& Stack, void* Result)
{
    UObject* WorldContext = nullptr;
    Stack.StepCompiledIn(&WorldContext);
    auto& Params = Stack.StepCompiledInRef<FGodzillaSpawnParams>();
    Stack.IncrementCode();

    AActor* Pawn = nullptr;
    if (Params.PawnClass)
        Pawn = UWorld::SpawnActor(Params.PawnClass, Params.SpawnTransform, nullptr, Params.CollisionOverride ? Params.CollisionOverride : 2);
    BORON_LOG("[Boron][Godzilla] SpawnPawn class %p -> %p at %.0f %.0f %.0f\n", Params.PawnClass, Pawn, (float)Params.SpawnTransform.Translation.X, (float)Params.SpawnTransform.Translation.Y, (float)Params.SpawnTransform.Translation.Z);
    *(AActor**)Result = Pawn;
}

struct FGodzillaSavedItem
{
    const UFortItemDefinition* Def;
    int32 Count;
    int32 LoadedAmmo;
};

struct FGodzillaSavedState
{
    float Health = 100.f;
    float Shield = 0.f;
    std::vector<FGodzillaSavedItem> Items;
    uint8 AbilitySetHandle[0x38] = {};
    bool bHasAbilitySetHandle = false;
};

static std::unordered_map<void*, FGodzillaSavedState>& GodzillaSaved()
{
    static std::unordered_map<void*, FGodzillaSavedState> Saved;
    return Saved;
}

static void GodzillaSaveState(AFortPlayerControllerAthena* Controller, AFortPlayerPawnAthena* Pawn)
{
    auto& State = GodzillaSaved()[Controller];
    State.Health = Pawn->GetHealth();
    State.Shield = Pawn->GetShield();
    State.Items.clear();
    if (!Controller->WorldInventory)
        return;
    auto& Entries = Controller->WorldInventory->Inventory.ReplicatedEntries;
    for (int i = 0; i < Entries.Num(); i++)
    {
        auto& Entry = Entries.Get(i, FFortItemEntry::Size());
        if (Entry.ItemDefinition)
            State.Items.push_back({ Entry.ItemDefinition, Entry.Count, Entry.LoadedAmmo });
    }
}

static void GodzillaRestoreState(AFortPlayerControllerAthena* Controller, AFortPlayerPawnAthena* Pawn)
{
    auto It = GodzillaSaved().find(Controller);
    if (It == GodzillaSaved().end())
        return;
    auto State = It->second;
    GodzillaSaved().erase(It);

    if (State.bHasAbilitySetHandle)
    {
        auto KismetCdo = (UObject*)UFortKismetLibrary::GetDefaultObj();
        NPCConversation::FParams Params;
        if (NPCConversation::Prepare(Params, KismetCdo, "UnequipFortAbilitySet"))
        {
            if (auto HandleParam = Params.Param("AbilitySetHandle"))
            {
                memcpy(HandleParam, State.AbilitySetHandle, sizeof(State.AbilitySetHandle));
                bool bOk = NPCConversation::TryProcessEvent(KismetCdo, Params.Fn, Params.Data.data());
                BORON_LOG("[Boron][Godzilla] giant ability set removed %d\n", (int)bOk);
            }
        }
    }

    auto PlayerState = (AFortPlayerStateAthena*)Controller->PlayerState;
    auto GrantEffect = (UObject*)FindObject<UClass>(L"/SourFork/RiftGate/GE_Grant_SourFork.GE_Grant_SourFork_C");
    if (PlayerState && PlayerState->AbilitySystemComponent && GrantEffect)
    {
        auto Asc = (UObject*)PlayerState->AbilitySystemComponent;
        NPCConversation::FParams Params;
        if (NPCConversation::Prepare(Params, Asc, "RemoveActiveGameplayEffectBySourceEffect"))
        {
            auto EffectParam = Params.Param("GameplayEffect");
            auto Stacks = Params.Param("StacksToRemove");
            if (EffectParam)
                *(UObject**)EffectParam = GrantEffect;
            if (Stacks)
                *(int32*)Stacks = -1;
            bool bOk = NPCConversation::TryProcessEvent(Asc, Params.Fn, Params.Data.data());
            BORON_LOG("[Boron][Godzilla] GE_Grant_SourFork removed %d\n", (int)bOk);
        }
    }

    Pawn->SetHealth(State.Health);
    Pawn->SetShield(State.Shield);

    auto Inventory = Controller->WorldInventory;
    if (!Inventory)
        return;
    int Given = 0;
    for (auto& Saved : State.Items)
    {
        FFortItemEntry* Existing = nullptr;
        auto& Entries = Inventory->Inventory.ReplicatedEntries;
        for (int i = 0; i < Entries.Num() && !Existing; i++)
            if (Entries.Get(i, FFortItemEntry::Size()).ItemDefinition == Saved.Def)
                Existing = &Entries.Get(i, FFortItemEntry::Size());
        if (!Existing)
        {
            Inventory->GiveItem(Saved.Def, Saved.Count, Saved.LoadedAmmo, 0, false);
            Given++;
        }
        else if (Existing->Count < Saved.Count)
        {
            Existing->Count = Saved.Count;
            Inventory->UpdateEntry(*Existing);
            Given++;
        }
    }

    auto& Entries = Inventory->Inventory.ReplicatedEntries;
    for (int i = 0; i < Entries.Num(); i++)
    {
        auto& Entry = Entries.Get(i, FFortItemEntry::Size());
        if (Entry.ItemDefinition && Entry.ItemDefinition->IsA(UFortWeaponMeleeItemDefinition::StaticClass()))
        {
            Controller->ServerExecuteInventoryItem(Entry.ItemGuid);
            break;
        }
    }
    BORON_LOG("[Boron][Godzilla] restored hp %.0f shield %.0f, %d items given back\n", State.Health, State.Shield, Given);
}

static AActor* g_GodzillaSkyPlaced = nullptr;

static void GodzillaSwitchToGiant(UObject* Context, FFrame& Stack, void* Result)
{
    AActor* Giant = nullptr;
    AFortPlayerControllerAthena* Controller = nullptr;
    Stack.StepCompiledIn(&Giant);
    Stack.StepCompiledIn(&Controller);
    Stack.IncrementCode();

    *(AActor**)Result = nullptr;
    if (!Giant || !Controller)
        return;

    auto OldPawn = (AActor*)Controller->Pawn;
    static auto GiantClass = FindClass("FortGiantPlayerPawn");
    if (OldPawn && GiantClass && OldPawn->IsA(GiantClass))
    {
        Giant->K2_DestroyActor();
        *(AActor**)Result = OldPawn;
        return;
    }
    if (OldPawn)
        GodzillaSaveState(Controller, (AFortPlayerPawnAthena*)OldPawn);
    GodzillaSetObj(Giant, "ReplacedPawn", OldPawn);
    GodzillaSetObj(Giant, "EffectiveReplacedPawn", OldPawn);
    NPCConversation::SetBool(Giant, "bIsReplacingFortnitePawn", true);

    if (OldPawn)
    {
        bool bFalse = false;
        OldPawn->SetActorHiddenInGame(true);
        NPCConversation::CallSingle(OldPawn, "SetActorEnableCollision", &bFalse, 1);
        Controller->UnPossess();
    }
    Controller->Possess(Giant);

    auto AbilitySet = (UFortAbilitySet*)GodzillaGetObj(Giant, "GiantAbilitySet");
    auto PlayerState = (AFortPlayerStateAthena*)Controller->PlayerState;
    if (AbilitySet && PlayerState && PlayerState->AbilitySystemComponent)
    {
        auto KismetCdo = (UObject*)UFortKismetLibrary::GetDefaultObj();
        NPCConversation::FParams Params;
        if (NPCConversation::Prepare(Params, KismetCdo, "EquipFortAbilitySet"))
        {
            auto Iface = Params.Param("AbilitySystemInterfaceActor");
            auto SetParam = Params.Param("AbilitySet");
            auto Ret = Params.Param("ReturnValue");
            if (Iface && SetParam && Ret)
            {
                auto Owner = (UObject*)PlayerState->AbilitySystemComponent->GetOwner();
                *(UObject**)Iface = Owner;
                *(const void**)(Iface + 8) = Owner->GetInterface(IFortAbilitySystemInterface::StaticClass());
                *(UObject**)SetParam = AbilitySet;
                if (NPCConversation::TryProcessEvent(KismetCdo, Params.Fn, Params.Data.data()))
                {
                    auto& Saved = GodzillaSaved()[Controller];
                    memcpy(Saved.AbilitySetHandle, Ret, sizeof(Saved.AbilitySetHandle));
                    Saved.bHasAbilitySetHandle = true;
                }
            }
        }
    }
    g_GodzillaTransformed = true;

    auto WalkingClass = (UObject*)FindObject<UClass>(L"/SourFork/MovementMode/SourForkWalking/MME_SourForkWalking.MME_SourForkWalking_C");
    auto MmeLibraryClass = FindClass("FortMovementModeExt_BlueprintLibrary");
    auto MmeLibrary = MmeLibraryClass ? (UObject*)MmeLibraryClass->GetDefaultObj() : nullptr;
    if (WalkingClass && MmeLibrary)
    {
        NPCConversation::FParams Params;
        if (NPCConversation::Prepare(Params, MmeLibrary, "ActivateRegisteredMovementModeExtension"))
        {
            auto ClassParam = Params.Param("ExtensionSubcalss");
            auto ActorParam = Params.Param("Actor");
            auto Ret = Params.Param("ReturnValue");
            if (ClassParam && ActorParam)
            {
                *(UObject**)ClassParam = WalkingClass;
                *(AActor**)ActorParam = Giant;
                NPCConversation::TryProcessEvent(MmeLibrary, Params.Fn, Params.Data.data());
                BORON_LOG("[Boron][Godzilla] SourForkWalking activated runtime %p\n", Ret ? *(void**)Ret : nullptr);
            }
        }
    }
    else
        BORON_LOG("[Boron][Godzilla] SourForkWalking missing class %p lib %p\n", WalkingClass, MmeLibrary);

    NPCConversation::CallSingle(Giant, "TryEquipDefaultItem", nullptr, 0);

    BORON_LOG("[Boron][Godzilla] SwitchToGiant giant %p old %p pawn now %p abilityset %p\n", Giant, OldPawn, (void*)Controller->Pawn, AbilitySet);
    *(AActor**)Result = Giant;
}

static int GodzillaCancelStandInAbility(AFortPlayerControllerAthena* Controller)
{
    static auto AbilityClass = FindClass("FortGameplayAbility_PlayAsStandInPawn");
    auto PlayerState = (UObject*)Controller->PlayerState;
    if (!AbilityClass || !PlayerState)
        return 0;
    std::vector<UObject*> Found;
    for (int i = 0; i < TUObjectArray::Num(); i++)
    {
        auto Object = (UObject*)TUObjectArray::GetObjectByIndex(i);
        if (Object && Object->Class && !Object->IsDefaultObject() && Object->Outer == PlayerState && Object->IsA(AbilityClass))
            Found.push_back(Object);
    }
    for (auto Ability : Found)
        NPCConversation::CallSingle(Ability, "K2_CancelAbility", nullptr, 0);
    return (int)Found.size();
}

static void GodzillaSwitchBack(UObject* Context, FFrame& Stack, void* Result)
{
    AFortPlayerControllerAthena* Controller = nullptr;
    Stack.StepCompiledIn(&Controller);
    Stack.IncrementCode();

    *(AActor**)Result = nullptr;
    if (!Controller)
        return;

    auto Giant = (AActor*)Controller->Pawn;
    auto OldPawn = (AActor*)GodzillaGetObj(Giant, "ReplacedPawn");
    if (!OldPawn)
        return;

    bool bTrue = true;
    bool bFalse = false;
    auto SkyLocation = Giant->K2_GetActorLocation();
    FVector Probe = SkyLocation;
    Probe.Z = -99999.f;
    auto Ground = UFortKismetLibrary::FindGroundLocationAt(UWorld::GetWorld(), nullptr, Probe, 200000.f, -200000.f, FName(L"FortDynamicMeshPhysics"));
    if (Ground.Z > -90000.f)
        SkyLocation.Z = Ground.Z;
    SkyLocation.Z += 7500.0;
    auto GiantRotation = Giant->K2_GetActorRotation();
    int Cancelled = GodzillaCancelStandInAbility(Controller);
    BORON_LOG("[Boron][Godzilla] stand-in ability cancelled %d, pawn now %p\n", Cancelled, (void*)Controller->Pawn);
    OldPawn->SetActorHiddenInGame(false);
    NPCConversation::CallSingle(OldPawn, "SetActorEnableCollision", &bTrue, 1);
    bool bTeleported = OldPawn->K2_TeleportTo(SkyLocation, GiantRotation);
    g_GodzillaSkyPlaced = OldPawn;
    if ((AActor*)Controller->Pawn != OldPawn)
    {
        Controller->UnPossess();
        Controller->Possess(OldPawn);
    }
    if (!Giant->bActorIsBeingDestroyed)
        Giant->K2_DestroyActor();
    NPCConversation::CallSingle(OldPawn, "BeginSkydiving", &bFalse, 1);
    BORON_LOG("[Boron][Godzilla] sky drop at %.0f %.0f %.0f teleported %d\n", (float)SkyLocation.X, (float)SkyLocation.Y, (float)SkyLocation.Z, (int)bTeleported);
    GodzillaRestoreState(Controller, (AFortPlayerPawnAthena*)OldPawn);

    BORON_LOG("[Boron][Godzilla] SwitchBack giant %p -> pawn %p\n", Giant, OldPawn);
    *(AActor**)Result = OldPawn;
}

static void GodzillaTeleportPlayerPawn(UObject* Context, FFrame& Stack, void* Result)
{
    UObject* WorldContext = nullptr;
    AActor* Pawn = nullptr;
    FVector Location{};
    FRotator Rotation{};
    bool bIgnoreCollision = false;
    bool bIgnoreKillVolume = false;
    Stack.StepCompiledIn(&WorldContext);
    Stack.StepCompiledIn(&Pawn);
    Stack.StepCompiledIn(&Location);
    Stack.StepCompiledIn(&Rotation);
    Stack.StepCompiledIn(&bIgnoreCollision);
    Stack.StepCompiledIn(&bIgnoreKillVolume);
    Stack.IncrementCode();

    bool bOk = false;
    if (Pawn && Pawn == g_GodzillaSkyPlaced)
    {
        g_GodzillaSkyPlaced = nullptr;
        bOk = true;
    }
    else
        bOk = Pawn && Pawn->K2_TeleportTo(Location, Rotation);
    BORON_LOG("[Boron][Godzilla] TeleportPlayerPawn %p to %.0f %.0f %.0f -> %d\n", Pawn, (float)Location.X, (float)Location.Y, (float)Location.Z, (int)bOk);
    *(bool*)Result = bOk;
}

static void InstallGodzillaHooks()
{
    static bool bDone = false;
    if (bDone)
        return;
    auto SourForkLib = FindClass("SourForkFunctionLibrary");
    auto GiantLib = FindClass("FortGiantPawnFunctionLibrary");
    if (!SourForkLib || !GiantLib)
        return;
    bDone = true;

    auto SourForkCdo = SourForkLib->GetDefaultObj();
    auto GiantCdo = GiantLib->GetDefaultObj();
    UFunction* Fns[] = {
        SourForkCdo->GetFunction("SpawnSourForkPawn"),
        GiantCdo->GetFunction("SpawnGiantPawn"),
        GiantCdo->GetFunction("SwitchToGiant"),
        GiantCdo->GetFunction("SwitchBackFromAndDestroyGiant"),
    };
    void* Detours[] = { (void*)GodzillaSpawnPawn, (void*)GodzillaSpawnPawn, (void*)GodzillaSwitchToGiant, (void*)GodzillaSwitchBack };
    for (int i = 0; i < 4; i++)
        if (Fns[i])
            Hooking::ExecHook(Fns[i], Detours[i]);

    auto MissionLib = FindClass("FortMissionLibrary");
    auto TeleportFn = MissionLib ? MissionLib->GetDefaultObj()->GetFunction("TeleportPlayerPawn") : nullptr;
    if (TeleportFn)
        Hooking::ExecHook(TeleportFn, GodzillaTeleportPlayerPawn);
    BORON_LOG("[Boron][Godzilla] TeleportPlayerPawn hook %p\n", TeleportFn);
    BORON_LOG("[Boron][Godzilla] hooks %p %p %p %p\n", Fns[0], Fns[1], Fns[2], Fns[3]);
}

static UObject* GodzillaGameStateComp()
{
    static UClass* CompClass = nullptr;
    if (!CompClass)
        CompClass = (UClass*)FindObject<UClass>(L"/SourFork/Gameplay/SourForkGamestateComp.SourForkGamestateComp_C");
    auto GameState = (AActor*)UWorld::GetWorld()->GameState;
    return CompClass && GameState ? (UObject*)GameState->GetComponentByClass(CompClass) : nullptr;
}

static void TransformGodzillaPlayer()
{
    auto Comp = GodzillaGameStateComp();
    auto GameMode = (AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode;
    if (!Comp || !GameMode)
        return;

    AFortPlayerControllerAthena* Best = nullptr;
    double BestDist = 25000.0 * 25000.0;
    for (auto& Uncasted : GameMode->AlivePlayers)
    {
        auto Player = (AFortPlayerControllerAthena*)Uncasted;
        if (!Player || !Player->MyFortPawn)
            continue;
        auto Loc = Player->MyFortPawn->K2_GetActorLocation();
        double DX = Loc.X - g_GodzillaGateLocation.X, DY = Loc.Y - g_GodzillaGateLocation.Y;
        if (DX * DX + DY * DY < BestDist)
        {
            BestDist = DX * DX + DY * DY;
            Best = Player;
        }
    }
    g_GodzillaTransformed = true;
    if (!Best)
    {
        BORON_LOG("[Boron][Godzilla] gate used but no player near it\n");
        return;
    }

    NPCConversation::FParams Params;
    if (!NPCConversation::Prepare(Params, Comp, "SpawnSourForkAndTakeControl"))
    {
        BORON_LOG("[Boron][Godzilla] SpawnSourForkAndTakeControl not found\n");
        return;
    }
    if (auto ControllerParam = Params.Param("Controller"))
        *(UObject**)ControllerParam = Best;
    bool bOk = NPCConversation::TryProcessEvent(Comp, Params.Fn, Params.Data.data());
    auto ActivePawnProp = Comp->GetProperty("ActivePawn");
    BORON_LOG("[Boron][Godzilla] SpawnSourForkAndTakeControl(%p) %d pawn now %p ActivePawn %p\n", Best, (int)bOk, (void*)Best->Pawn, ActivePawnProp ? NPCConversation::At<void*>(Comp, ReadPropertyOffset(ActivePawnProp)) : nullptr);
}

static UClass* GodzillaGateClass()
{
    static UClass* Class = nullptr;
    static bool bTried = false;
    if (!bTried)
    {
        bTried = true;
        Class = (UClass*)FindObject<UClass>(L"/SourFork/RiftGate/Actor/SourFork_RiftGate.SourFork_RiftGate_C");
    }
    return Class;
}

static UObject* FindGodzillaGate(UClass* GateClass)
{
    for (int i = 0; i < TUObjectArray::Num(); i++)
    {
        auto Object = (UObject*)TUObjectArray::GetObjectByIndex(i);
        if (Object && Object->Class && !Object->IsDefaultObject() && Object->IsA(GateClass) && !((AActor*)Object)->bActorIsBeingDestroyed)
            return Object;
    }
    return nullptr;
}

bool UFortGameStateComponent_BattleRoyaleGamePhaseLogic::IsGodzillaPortalSupported()
{
    return VersionInfo.FortniteVersion >= 33.20 && VersionInfo.FortniteVersion < 34.0;
}

static void UpdateGodzillaPortalState()
{
    using Logic = UFortGameStateComponent_BattleRoyaleGamePhaseLogic;
    if (!Logic::IsGodzillaPortalSupported())
        return;

    static double Last = -10;
    auto Now = UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());
    if (Now - Last < 5.0)
        return;
    Last = Now;

    InstallGodzillaHooks();

    if (!IsBattleRoyalePlaylist())
        Logic::GodzillaPortalState = Logic::GodzillaPortal_NotBR;
    else if (!g_GodzillaZone)
        Logic::GodzillaPortalState = Logic::GodzillaPortal_Loading;
    else if (auto GateClass = GodzillaGateClass())
    {
        auto Gate = (AActor*)FindGodzillaGate(GateClass);
        bool bGateUp = Gate != nullptr;
        if (Gate && !g_GodzillaTransformed)
        {
            if (!g_GodzillaGateSeen)
            {
                BORON_LOG("[Boron][Godzilla] gate up %p\n", Gate);
            }
            g_GodzillaGateSeen = true;
            g_GodzillaGateLocation = Gate->K2_GetActorLocation();
        }
        if (g_GodzillaTransformed)
        {
            static void* LastActive = (void*)1;
            auto Comp = GodzillaGameStateComp();
            auto Active = Comp ? GodzillaGetObj(Comp, "ActivePawn") : nullptr;
            if (Active != LastActive)
                BORON_LOG("[Boron][Godzilla] ActivePawn now %p\n", Active);
            LastActive = Active;
            if (Active)
            {
                auto PowerProp = Comp->GetProperty("SourForkPercentPowerLevel");
                auto AliveProp = Comp->GetProperty("TimeBeenAlive");
                double Power = PowerProp ? NPCConversation::At<double>(Comp, ReadPropertyOffset(PowerProp)) : -1.0;
                double Alive = AliveProp ? NPCConversation::At<double>(Comp, ReadPropertyOffset(AliveProp)) : -1.0;
                auto GiantPawn = (AFortPlayerPawnAthena*)Active;
                auto Loc = ((AActor*)Active)->K2_GetActorLocation();
                BORON_LOG("[Boron][Godzilla] power %.3f alive %.1f hp %.0f shield %.0f z %.0f\n", Power, Alive, GiantPawn->GetHealth(), GiantPawn->GetShield(), (float)Loc.Z);
            }
        }
        else if (!Gate && g_GodzillaGateSeen && !g_GodzillaTransformed)
        {
            static double GoneAt = -1;
            if (GoneAt < 0)
                GoneAt = Now;
            auto Comp = GodzillaGameStateComp();
            if (Comp && GodzillaGetObj(Comp, "ActivePawn"))
            {
                g_GodzillaTransformed = true;
                BORON_LOG("[Boron][Godzilla] game transformed the player itself\n");
            }
            else if (Now - GoneAt >= 12.0)
                TransformGodzillaPlayer();
        }
        Logic::GodzillaPortalState = bGateUp ? Logic::GodzillaPortal_Open : (g_GodzillaRequested ? Logic::GodzillaPortal_Requested : Logic::GodzillaPortal_Ready);
    }
    else
        Logic::GodzillaPortalState = Logic::GodzillaPortal_Missing;
}

int UFortGameStateComponent_BattleRoyaleGamePhaseLogic::SpawnGodzillaPortalNow()
{
    if (!IsGodzillaPortalSupported())
        return GodzillaPortal_Missing;
    if (!IsBattleRoyalePlaylist())
        return GodzillaPortalState = GodzillaPortal_NotBR;
    if (!g_GodzillaZone)
        return GodzillaPortalState = GodzillaPortal_Loading;
    auto GateClass = GodzillaGateClass();
    if (!GateClass)
        return GodzillaPortalState = GodzillaPortal_Missing;
    if (FindGodzillaGate(GateClass))
        return GodzillaPortalState = GodzillaPortal_Open;
    if (g_GodzillaRequested)
        return GodzillaPortalState = GodzillaPortal_Requested;

    FVector Center = g_GodzillaZone->NextCenter;
    FVector Probe = Center;
    Probe.Z = -99999.f;
    auto Ground = UFortKismetLibrary::FindGroundLocationAt(UWorld::GetWorld(), nullptr, Probe, 200000.f, -200000.f, FName(L"FortDynamicMeshPhysics"));
    Center.Z = (Ground.Z > -90000.f ? Ground.Z : 5000.f) + 50.f;

    FQuat Rotation{};
    Rotation.W = 1.0;
    auto Gate = ABuildingSMActor::K2_SpawnBuildingActor(UWorld::GetWorld(), GateClass, FTransform(Center, Rotation), nullptr, nullptr, false, false);
    BORON_LOG("[Boron][Godzilla] K2_SpawnBuildingActor %p at %.0f %.0f %.0f\n", Gate, (float)Center.X, (float)Center.Y, (float)Center.Z);
    if (!Gate)
        return GodzillaPortalState = GodzillaPortal_Missing;

    auto Comp = GodzillaGameStateComp();
    BORON_LOG("[Boron][Godzilla] SourForkGamestateComp %p\n", Comp);
    if (Comp)
    {
        auto ActiveProp = Comp->GetProperty("SourForkActiveThisGame");
        BORON_LOG("[Boron][Godzilla] SourForkActiveThisGame was %d\n", ActiveProp ? (int)NPCConversation::At<uint8>(Comp, ReadPropertyOffset(ActiveProp)) : -1);
        NPCConversation::SetBool(Comp, "SourForkActiveThisGame", true);

        NPCConversation::FParams Params;
        if (NPCConversation::Prepare(Params, Comp, "SourForkPortalSpawned"))
        {
            auto ActorParam = Params.Param("PortalActor");
            auto LocationParam = Params.Param("PortalLocation");
            if (ActorParam)
                *(UObject**)ActorParam = Gate;
            if (LocationParam)
                memcpy(LocationParam, &Center, FVector::Size());
            bool bOk = NPCConversation::TryProcessEvent(Comp, Params.Fn, Params.Data.data());
            BORON_LOG("[Boron][Godzilla] SourForkPortalSpawned %d (actor %p loc %p)\n", (int)bOk, ActorParam, LocationParam);
        }
        else
            BORON_LOG("[Boron][Godzilla] SourForkPortalSpawned not found\n");
    }

    g_GodzillaGateLocation = Center;
    g_GodzillaTransformed = false;
    g_GodzillaRequested = true;
    return GodzillaPortalState = GodzillaPortal_Requested;
}

static void TickLevelInjectionManagers(int SafeZonePhase, const FVector& ZoneCenter)
{
    if (g_ArenaRequested || SafeZonePhase < 4 || !UFortGameStateComponent_BattleRoyaleGamePhaseLogic::IsLootIslandSupported() || !IsBattleRoyalePlaylist())
        return;

    UFortGameStateComponent_BattleRoyaleGamePhaseLogic::LootIslandState = InjectDemonArena(ZoneCenter);
}

void UFortGameStateComponent_BattleRoyaleGamePhaseLogic::StartNewSafeZonePhase(int NewSafeZonePhase, bool bInitial)
{
    float TimeSeconds = (float)UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());
    auto& Array = SafeZoneIndicator->SafeZonePhases;

    if (Array.IsValidIndex(NewSafeZonePhase))
    {
        if (Array.IsValidIndex(NewSafeZonePhase - 1))
        {
            auto& PreviousPhaseInfo = Array.Get(NewSafeZonePhase - 1, FFortSafeZonePhaseInfo::Size());

            SafeZoneIndicator->PreviousCenter = PreviousPhaseInfo.Center;
            SafeZoneIndicator->PreviousRadius = PreviousPhaseInfo.Radius;
        }

        auto& PhaseInfo = Array.Get(NewSafeZonePhase, FFortSafeZonePhaseInfo::Size());

        SafeZoneIndicator->NextCenter = PhaseInfo.Center;
        SafeZoneIndicator->NextRadius = PhaseInfo.Radius;
        SafeZoneIndicator->NextMegaStormGridCellThickness = PhaseInfo.MegaStormGridCellThickness;

        if (Array.IsValidIndex(NewSafeZonePhase + 1))
        {
            auto& NextPhaseInfo = Array.Get(NewSafeZonePhase + 1, FFortSafeZonePhaseInfo::Size());

            if (SafeZoneIndicator->FutureReplicator)
            {
                SafeZoneIndicator->FutureReplicator->NextNextCenter = NextPhaseInfo.Center;
                SafeZoneIndicator->FutureReplicator->NextNextRadius = NextPhaseInfo.Radius;
            }

            SafeZoneIndicator->NextNextCenter = NextPhaseInfo.Center;
            SafeZoneIndicator->NextNextRadius = NextPhaseInfo.Radius;
            SafeZoneIndicator->NextNextMegaStormGridCellThickness = NextPhaseInfo.MegaStormGridCellThickness;
        }

        SafeZoneIndicator->SafeZoneStartShrinkTime = LategameConfig::bLateGame && LategameConfig::bLateGameLongZone ? 676767.f : TimeSeconds + PhaseInfo.WaitTime;
        SafeZoneIndicator->SafeZoneFinishShrinkTime = SafeZoneIndicator->SafeZoneStartShrinkTime + PhaseInfo.ShrinkTime;

        SafeZoneIndicator->CurrentDamageInfo = PhaseInfo.DamageInfo;
        SafeZoneIndicator->OnRep_CurrentDamageInfo();

        auto OldPhase = SafeZoneIndicator->CurrentPhase;
        SafeZoneIndicator->CurrentPhase = NewSafeZonePhase;
        SafeZoneIndicator->OnRep_CurrentPhase();

        SafeZoneIndicator->OnSafeZonePhaseChanged.Process();
        TickLevelInjectionManagers(NewSafeZonePhase, PhaseInfo.Center);

        auto& SafeZoneState = *(uint8_t*)(__int64(&SafeZoneIndicator->FutureReplicator) - 0x4);
        SafeZoneState = 2;
        bool bInitial = OldPhase <= 0;

        SafeZoneIndicator->OnSafeZoneStateChange(2, bInitial);
        SafeZoneIndicator->SafezoneStateChangedDelegate.Process(SafeZoneIndicator, 2);

        SetGamePhaseStep(EAthenaGamePhaseStep::StormHolding);

        auto GameMode = (AFortGameModeAthena*)UWorld::GetWorld()->AuthorityGameMode;
        if (!bInitial)
            for (auto& UncastedPlayer : GameMode->AlivePlayers)
            {
                auto PlayerController = (AFortPlayerControllerAthena*)UncastedPlayer;

                PlayerController->GetQuestManager(1)->SendStatEvent(PlayerController, EFortQuestObjectiveStatEvent::GetStormPhase(), 1, false);
            }
    }
}

void UFortGameStateComponent_BattleRoyaleGamePhaseLogic::StartAircraftPhase()
{
    static auto GamePhaseOffset = this->GetOffset("GamePhase");
    auto& _GamePhase = *(EAthenaGamePhase*)(__int64(this) + GamePhaseOffset);

    if (_GamePhase >= EAthenaGamePhase::Aircraft)
        return;

    auto Time = UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());

    auto GameMode = (AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode;
    auto Playlist = VersionInfo.FortniteVersion >= 3.5 && GameMode->HasWarmupRequiredPlayerCount()
                        ? (GameMode->GameState->HasCurrentPlaylistInfo() ? GameMode->GameState->CurrentPlaylistInfo.BasePlaylist : GameMode->GameState->CurrentPlaylistData)
                        : nullptr;

    if constexpr (DiscordWebhookConfig::WebhookURL && *DiscordWebhookConfig::WebhookURL)
    {
        auto curl = curl_easy_init();

        curl_easy_setopt(curl, CURLOPT_URL, DiscordWebhookConfig::WebhookURL);
        curl_slist* headers = curl_slist_append(NULL, "Content-Type: application/json");
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

        char version[6];

        sprintf_s(version, VersionInfo.FortniteVersion >= 5.00 || VersionInfo.FortniteVersion < 1.2 ? "%.2f" : "%.1f", VersionInfo.FortniteVersion);

        auto payload = UEAllocatedString("{\"embeds\": [{\"title\": \"Match has started!\", \"fields\": [{\"name\":\"Version\",\"value\":\"") + version + "\"}, {\"name\":\"Playlist\",\"value\":\"" +
                       (Playlist ? Playlist->PlaylistName.ToString() : "Playlist_DefaultSolo") + "\"},{\"name\":\"Players\",\"value\":\"" + std::to_string(GameMode->AlivePlayers.Num()).c_str() +
                       "\"}], \"color\": " +
                       "\"7237230\", \"footer\": {\"text\":\"Erbium\", "
                       "\"icon_url\":\"https://cdn.discordapp.com/attachments/1341168629378584698/1436803905119064105/"
                       "L0WnFa.png.png?ex=6910ef69&is=690f9de9&hm=01a0888b46647959b38ee58df322048ab49e2a5a678e52d4502d9c5e3978d805&\"}, \"timestamp\":\"" +
                       iso8601() + "\"}] }";

        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, payload.c_str());

        curl_easy_perform(curl);

        curl_easy_cleanup(curl);
    }
    GUI::gsStatus = StartedMatch;
    sprintf_s(GUI::windowTitle,
              VersionInfo.EngineVersion >= 5.0 ? "Boron (FN %.2f, UE %.1f): Match started"
                                               : (VersionInfo.FortniteVersion >= 5.00 || VersionInfo.FortniteVersion < 1.2 ? "Boron (FN %.2f, UE %.2f): Match started" : "Boron (FN %.1f, UE %.2f): Match started"),
              VersionInfo.FortniteVersion, VersionInfo.EngineVersion);
    SetConsoleTitleA(GUI::windowTitle);

    if (GameRuleConfig::bJoinInProgress || (Playlist && Playlist->bAllowJoinInProgress))
        *(bool*)(uint64_t(&GameMode->WarmupRequiredPlayerCount) - 4) = false;

    if (bSkipAircraft)
    {
        printf("[GamePhaseLogic] Skipping aircraft\n");
        SetGamePhase(EAthenaGamePhase::SafeZones);
        SetGamePhaseStep(EAthenaGamePhaseStep::StormForming);

        return;
    }

    auto GameState = (AFortGameStateAthena*)UWorld::GetWorld()->GameState;

    if (VersionInfo.EngineVersion >= 5.4)
    {
        BORON_LOG("[Boron][Aircraft] StartAircraftPhase: MapInfo=%p FlightInfos=%d AircraftClass=%p\n",
               (void*)GameState->MapInfo,
               GameState->MapInfo ? GameState->MapInfo->FlightInfos.Num() : -1,
               GameState->MapInfo ? (void*)GameState->MapInfo->AircraftClass.Get() : nullptr);

        if (GameState->HasDefaultParachuteDeployTraceForGroundDistance())
        {
            BORON_LOG("[Boron][Aircraft] CH5 parachute deploy trace: %.1f -> 10000\n",
                   GameState->DefaultParachuteDeployTraceForGroundDistance);
            GameState->DefaultParachuteDeployTraceForGroundDistance = 10000.f;
            if (auto SetTraceFn = GameState->GetFunction("SetDefaultParachuteDeployTraceForGroundDistance"))
            {
                float Trace = 10000.f;
                GameState->ProcessEvent(SetTraceFn, &Trace);
            }
        }
        else
            printf("[Boron][Aircraft] CH5 parachute deploy trace prop MISSING on this build\n");
    }

    ZonePlanner::Apply(SafeZoneLocations);

    BORON_LOG("[Boron][Aircraft] dispatch: FlightInfos=%d lategame=%d zones=%d fn=%.2f ue=%.2f\n",
           GameState->MapInfo->FlightInfos.Num(), (int)LategameConfig::bLateGame,
           SafeZoneLocations.Num(), VersionInfo.FortniteVersion, VersionInfo.EngineVersion);

    if (GameState->MapInfo->FlightInfos.Num() > 0)
    {
        // TArray<TWeakObjectPtr<AFortAthenaAircraft>> Aircrafts;
        auto& FlightInfo = GameState->MapInfo->FlightInfos[0];

        if (LategameConfig::bLateGame)
        {
            /*if (VersionInfo.FortniteVersion < 16)
            {
                    GameState->GamePhase = 4;
                    GameState->GamePhaseStep = 7;
                    GameState->OnRep_GamePhase(3);
            }*/

            GameState->DefaultParachuteDeployTraceForGroundDistance = 2500.f;

            if (!SafeZoneLocations.IsValidIndex(LategameConfig::LateGameZone + 2))
            {
                printf("LateGame is not supported on this version!\n");
                return;
            }
            FVector Loc = SafeZoneLocations[LategameConfig::LateGameZone + 2];
            Loc.Z = 17500.f;

            FlightInfo.FlightSpeed = 0.f;

            FlightInfo.FlightStartLocation = Loc;

            FlightInfo.TimeTillFlightEnd = 7.f;
            FlightInfo.TimeTillDropEnd = 7.f;
            FlightInfo.TimeTillDropStart = 0.f;
            // GameState->bAircraftIsLocked = false;
            // GameState->SafeZonesStartTime = (float)UGameplayStatics::GetTimeSeconds(UWorld::GetWorld()) + 8.f;
        }

        if (!GameState->MapInfo->AircraftClass.Get())
            return;
        auto Aircraft = AFortAthenaAircraft::SpawnAircraft(UWorld::GetWorld(), GameState->MapInfo->AircraftClass, FlightInfo);

        if (!Aircraft)
            return;

        Aircraft->FlightElapsedTime = 0;
        Aircraft->DropStartTime = (float)Time + FlightInfo.TimeTillDropStart;
        Aircraft->DropEndTime = (float)Time + FlightInfo.TimeTillDropEnd;
        Aircraft->FlightStartTime = (float)Time;
        Aircraft->FlightEndTime = (float)Time + FlightInfo.TimeTillFlightEnd;
        Aircraft->ReplicatedFlightTimestamp = (float)Time;
        bAircraftIsLocked = true;

        if (VersionInfo.FortniteVersion >= 33)
        {
            BORON_LOG("[Boron][Aircraft] flight times: dropStart=%.1f dropEnd=%.1f flightEnd=%.1f speed=%.1f\n",
                   FlightInfo.TimeTillDropStart, FlightInfo.TimeTillDropEnd, FlightInfo.TimeTillFlightEnd, FlightInfo.FlightSpeed);
            if (LategameConfig::bLateGame)
            {
                Aircraft->DropEndTime = Aircraft->DropStartTime + 10.f;
                Aircraft->FlightEndTime = Aircraft->DropEndTime + 5.f;
                BORON_LOG("[Boron][Aircraft] lategame bus at (%.0f,%.0f,%.0f) zoneIdx=%d dropEnd=%.1f\n", (double)FlightInfo.FlightStartLocation.X, (double)FlightInfo.FlightStartLocation.Y,
                       (double)FlightInfo.FlightStartLocation.Z, LategameConfig::LateGameZone + 2, Aircraft->DropEndTime);
            }
            else if (Aircraft->DropEndTime - Aircraft->DropStartTime < 20.f)
            {
                auto NewEnd = FlightInfo.TimeTillFlightEnd - 5.f > FlightInfo.TimeTillDropStart + 20.f ? (float)Time + FlightInfo.TimeTillFlightEnd - 5.f : Aircraft->DropStartTime + 60.f;
                BORON_LOG("[Boron][Aircraft] drop window %.1fs too short -> dropEnd %.1f -> %.1f\n", Aircraft->DropEndTime - Aircraft->DropStartTime, Aircraft->DropEndTime, NewEnd);
                Aircraft->DropEndTime = NewEnd;
                if (Aircraft->FlightEndTime < NewEnd)
                    Aircraft->FlightEndTime = NewEnd + 5.f;
            }
        }

        for (auto& Player__Uncasted : ((AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode)->AlivePlayers)
        {
            auto Player = (AFortPlayerControllerAthena*)Player__Uncasted;
            auto Pawn = (AFortPlayerPawnAthena*)Player->Pawn;

            if (Pawn)
            {
                if (Pawn->Role == 3)
                {
                    if (Pawn->bIsInAnyStorm)
                    {
                        Pawn->bIsInAnyStorm = false;
                        Pawn->OnRep_IsInAnyStorm();
                    }
                }
                Pawn->bIsInsideSafeZone = true;
                Pawn->OnRep_IsInsideSafeZone();
                Pawn->OnEnteredAircraft.Process();
            }

            Player->ClientActivateSlot(0, 0, 0.f, true, true);
            if (Pawn)
                Pawn->K2_DestroyActor();
            auto Reset = (void (*)(AFortPlayerControllerAthena*))FindReset();
            if (Reset)
                Reset(Player);
            Player->ClientGotoState(FName(L"Spectating"));
        }

        Aircrafts_GameMode.Add(Aircraft);
        Aircrafts_GameState.Add(Aircraft);
        // SetAircrafts(Aircrafts);
        // OnRep_Aircrafts();

        if (VersionInfo.EngineVersion >= 5.4)
            BORON_LOG("[Boron][Aircraft] spawned bus=%p, Aircrafts_GameState.Num=%d\n", (void*)Aircraft, Aircrafts_GameState.Num());
    }
    else if (VersionInfo.EngineVersion >= 5.4)
    {
        // No flight path on this build (map's FlightInfos is empty; the proper bus needs the native
        // InitializeFlightPath). CH5 drop-in fallback: skydive players onto the map from center and go
        // straight to the storm, so the match is playable without a bus and never stalls in the empty
        // Aircraft phase. Pre-5.4 / bus-spawned paths fall through to the normal Aircraft phase below.
        BORON_LOG("[Boron][Aircraft] NO bus (FlightInfos empty) -> CH5 drop-in: skydiving players onto the map\n");

        auto Center = GameState->MapInfo->GetMapCenter();
        auto GameMode = (AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode;

        int dropped = 0;
        for (auto& P : GameMode->AlivePlayers)
        {
            auto Player = (AFortPlayerControllerAthena*)P;
            auto Pawn = Player ? (AFortPlayerPawnAthena*)Player->Pawn : nullptr;
            if (!Pawn)
                continue;

            FVector Loc = Center;
            Loc.X += (float)(rand() % 16000) - 8000.f;
            Loc.Y += (float)(rand() % 16000) - 8000.f;
            Loc.Z = 15000.f;

            if (Pawn->bIsInAnyStorm)
            {
                Pawn->bIsInAnyStorm = false;
                Pawn->OnRep_IsInAnyStorm();
            }
            Pawn->bIsInsideSafeZone = true;
            Pawn->OnRep_IsInsideSafeZone();

            Pawn->K2_TeleportTo(Loc, FRotator());
            Pawn->BeginSkydiving(false);
            dropped++;
        }

        BORON_LOG("[Boron][Aircraft] drop-in: %d players skydiving from center %.0f,%.0f\n", dropped, Center.X, Center.Y);

        SetGamePhase(EAthenaGamePhase::SafeZones);
        SetGamePhaseStep(EAthenaGamePhaseStep::StormForming);
        return;
    }

    SetGamePhase(EAthenaGamePhase::Aircraft);
    SetGamePhaseStep(EAthenaGamePhaseStep::BusLocked);
}

uint64_t Reset_ = 0;
uint64_t IsInsideSafeZone = 0;
void UFortGameStateComponent_BattleRoyaleGamePhaseLogic::Tick()
{
    TickDemonArenaVortex();
    UpdateLootIslandState();
    g_GodzillaZone = SafeZoneIndicator;
    UpdateGodzillaPortalState();
    auto Time = UGameplayStatics::GetTimeSeconds(UWorld::GetWorld());
    static auto GamePhaseOffset = this->GetOffset("GamePhase");
    auto& _GamePhase = *(EAthenaGamePhase*)(__int64(this) + GamePhaseOffset);

    if (_GamePhase == EAthenaGamePhase::Setup || _GamePhase == EAthenaGamePhase::Warmup || _GamePhase == EAthenaGamePhase::Aircraft || (_GamePhase == EAthenaGamePhase::SafeZones && !SafeZoneIndicator))
    {
        for (auto& UncastedPlayer : ((AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode)->AlivePlayers)
        {
            AFortPlayerControllerAthena::GrantOwedVictoryCrown((AFortPlayerControllerAthena*)UncastedPlayer);
            auto Pawn = (AFortPlayerPawnAthena*)((AFortPlayerControllerAthena*)UncastedPlayer)->MyFortPawn;
            if (!Pawn || (Pawn->bIsInsideSafeZone && !Pawn->bIsInAnyStorm))
                continue;

            Pawn->bIsInAnyStorm = false;
            Pawn->OnRep_IsInAnyStorm();
            Pawn->bIsInsideSafeZone = true;
            Pawn->OnRep_IsInsideSafeZone();
        }
    }

    static bool finishedFlight = false;
    if (!bSkipAircraft)
    {
        if (_GamePhase <= EAthenaGamePhase::Warmup)
        {
            static bool gettingReady = false;
            if (!bStartAircraft && !gettingReady)
            {
                if (((AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode)->AlivePlayers.Num() > 0 && WarmupEarlyCountdownDuration != -1 && WarmupEarlyCountdownDuration < Time)
                {
                    gettingReady = true;

                    SetGamePhaseStep(EAthenaGamePhaseStep::GetReady);
                    return;
                }
            }

            if (bStartAircraft || gettingReady)
            {
                if (bStartAircraft || (((AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode)->AlivePlayers.Num() > 0 && WarmupCountdownEndTime != -1 && WarmupCountdownEndTime < Time))
                {
                    StartAircraftPhase();

                    return;
                }
            }
        }

        if (_GamePhase == EAthenaGamePhase::Aircraft)
        {
            static bool busUnlocked = false;
            if (!busUnlocked)
            {
                if (((AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode)->AlivePlayers.Num() > 0 && Aircrafts_GameState[0].Get() && Aircrafts_GameState[0]->DropStartTime < Time)
                {
                    busUnlocked = true;

                    bAircraftIsLocked = false;
                    SetGamePhaseStep(EAthenaGamePhaseStep::BusFlying);
                    return;
                }
            }

            static bool startedForming = false;
            if (!startedForming)
            {
                if (((AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode)->AlivePlayers.Num() > 0 && Aircrafts_GameState[0].Get() && Aircrafts_GameState[0]->DropEndTime != -1 &&
                    Aircrafts_GameState[0]->DropEndTime < Time)
                {
                    startedForming = true;
                    auto GameState = (AFortGameStateAthena*)UWorld::GetWorld()->GameState;
                    auto GameMode = (AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode;

                    for (auto& Player__Uncasted : GameMode->AlivePlayers)
                    {
                        auto Player = (AFortPlayerControllerAthena*)Player__Uncasted;
                        if (!Player->PlayerState->bIsABot && Player->IsInAircraft())
                        {
                            Player->GetAircraftComponent()->ServerAttemptAircraftJump(FRotator{});
                        }
                    }

                    /*if (bLateGame)
                    {
                            GameState->GamePhase = EAthenaGamePhase::SafeZones;
                            GameState->GamePhaseStep = EAthenaGamePhaseStep::StormHolding;
                            GameState->OnRep_GamePhase(EAthenaGamePhase::Aircraft);
                    }*/
                    if (LategameConfig::bLateGame)
                        SafeZonesStartTime = (float)Time;
                    else
                        SafeZonesStartTime = (float)Time + 60.f;

                    SetGamePhase(EAthenaGamePhase::SafeZones);
                    SetGamePhaseStep(EAthenaGamePhaseStep::StormForming);
                    return;
                }
            }
        }

        if (!finishedFlight)
        {
            if (((AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode)->AlivePlayers.Num() > 0 && Aircrafts_GameState[0].Get() && Aircrafts_GameState[0]->FlightEndTime != -1 &&
                Aircrafts_GameState[0]->FlightEndTime < Time)
            {
                finishedFlight = true;
                auto Aircraft = Aircrafts_GameState[0].Get();

                Aircraft->K2_DestroyActor();
                Aircrafts_GameState.Clear();
                Aircrafts_GameMode.Clear();
                return;
            }
        }
    }
    else
    {
        if (!finishedFlight)
        {
            finishedFlight = true;

            SetGamePhase(EAthenaGamePhase::SafeZones);
            SetGamePhaseStep(EAthenaGamePhaseStep::StormForming);
        }
    }

    if (bEnableZones)
    {
        if (_GamePhase == EAthenaGamePhase::SafeZones)
        {
            static bool formedZone = false;
            if (!bPausedZone && finishedFlight && !formedZone)
            {
                if (((AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode)->AlivePlayers.Num() > 0 && SafeZonesStartTime != -1 && SafeZonesStartTime < Time)
                {
                    formedZone = true;
                    auto SafeZoneIndicator = SetupSafeZoneIndicator();
                    StartNewSafeZonePhase(LategameConfig::bLateGame ? LategameConfig::LateGameZone + 3 : 1, true);
                    return;
                }
            }

            static bool bUpdatedPhase = false;
            if (formedZone && SafeZoneIndicator)
            {
                if (SafeZoneIndicator->SafeZonePhases.IsValidIndex(SafeZoneIndicator->CurrentPhase))
                {
                    bool bStartedNewPhase = false;
                    if (!bPausedZone && !bUpdatedPhase && SafeZoneIndicator->SafeZoneStartShrinkTime < Time)
                    {
                        bUpdatedPhase = true;

                        auto& SafeZoneState = *(uint8_t*)(__int64(&SafeZoneIndicator->FutureReplicator) - 0x4);
                        SafeZoneState = 3;

                        SafeZoneIndicator->OnSafeZoneStateChange(3, false);
                        SafeZoneIndicator->SafezoneStateChangedDelegate.Process(SafeZoneIndicator, 3);

                        SetGamePhaseStep(EAthenaGamePhaseStep::StormShrinking);
                    }
                    else if (!bPausedZone && SafeZoneIndicator->SafeZoneFinishShrinkTime < Time)
                    {
                        bStartedNewPhase = true;

                        if (SafeZoneIndicator->SafeZonePhases.IsValidIndex(SafeZoneIndicator->CurrentPhase + 1))
                        {
                            StartNewSafeZonePhase(SafeZoneIndicator->CurrentPhase + 1);
                            bUpdatedPhase = false;
                        }
                    }
                }

                auto GameMode = (AFortGameMode*)UWorld::GetWorld()->AuthorityGameMode;
                static auto ZoneEffect = FindObject<UClass>(L"/Game/Athena/SafeZone/GE_OutsideSafeZoneDamage.GE_OutsideSafeZoneDamage_C");

                for (auto& UncastedPlayer : GameMode->AlivePlayers)
                {
                    auto Player = (AFortPlayerControllerAthena*)UncastedPlayer;
                    if (auto Pawn = Player->MyFortPawn)
                    {
                        bool bInZone = IsInCurrentSafeZone(Player->MyFortPawn->K2_GetActorLocation(), false);

                        if (!IsInCurrentSafeZone__Ptr)
                            bInZone = GameMode->IsInCurrentSafeZone(Player->MyFortPawn->K2_GetActorLocation(), false);

                        if (Pawn->bIsInsideSafeZone != bInZone || Pawn->bIsInAnyStorm != !bInZone)
                        {
                            printf("Pawn %s new storm status: %s\n", Pawn->Name.ToString().c_str(), bInZone ? "true" : "false");
                            {
                                auto PawnLoc = Player->MyFortPawn->K2_GetActorLocation();
                                int Cur = SafeZoneIndicator->CurrentPhase;
                                if (SafeZoneIndicator->SafeZonePhases.IsValidIndex(Cur))
                                {
                                    auto& Ph = SafeZoneIndicator->SafeZonePhases.Get(Cur, FFortSafeZonePhaseInfo::Size());
                                    double Dx = (double)PawnLoc.X - (double)Ph.Center.X, Dy = (double)PawnLoc.Y - (double)Ph.Center.Y;
                                    BORON_LOG("[Boron][Storm] pawn=(%.0f,%.0f,%.0f) phase=%d center=(%.0f,%.0f) radius=%.0f dist2d=%.0f inZone=%d\n", (double)PawnLoc.X, (double)PawnLoc.Y, (double)PawnLoc.Z, Cur, (double)Ph.Center.X, (double)Ph.Center.Y, (double)Ph.Radius, sqrt(Dx * Dx + Dy * Dy), (int)bInZone);
                                }
                            }
                            Pawn->bIsInAnyStorm = !bInZone;
                            Pawn->OnRep_IsInAnyStorm();
                            Pawn->bIsInsideSafeZone = bInZone;
                            Pawn->OnRep_IsInsideSafeZone();

                            static int StormDiag = 0;
                            if (StormDiag++ < 3)
                                BORON_LOG("[Boron][Storm] flags InsideOff=0x%x mask=0x%x AnyStormOff=0x%x mask=0x%x readback inside=%d anystorm=%d\n", AFortPlayerPawnAthena::bIsInsideSafeZone__Offset, AFortPlayerPawnAthena::bIsInsideSafeZone__FieldMask, AFortPlayerPawnAthena::bIsInAnyStorm__Offset, AFortPlayerPawnAthena::bIsInAnyStorm__FieldMask, (int)Pawn->bIsInsideSafeZone, (int)Pawn->bIsInAnyStorm);

                            /*auto AbilitySystemComponent = Player->PlayerState->AbilitySystemComponent;
                            if (AbilitySystemComponent)
                            {
                                    for (int i = 0; i < AbilitySystemComponent->ActiveGameplayEffects.GameplayEffects_Internal.Num(); i++)
                                    {
                                            auto& Effect = AbilitySystemComponent->ActiveGameplayEffects.GameplayEffects_Internal.Get(i, FActiveGameplayEffect::Size());

                                            printf("%s %s\n", Effect.Spec.Def->Name.ToString().c_str(), Effect.Spec.Def->Class->Name.ToString().c_str());
                                            if (Effect.Spec.Def->Class == ZoneEffect)
                                            {
                                                    auto Handle = *(FActiveGameplayEffectHandle*)(__int64(&Effect) + 0xc);

                                                    AbilitySystemComponent->SetActiveGameplayEffectLevel(Handle, SafeZoneIndicator->CurrentPhase);

                                                    // 1.f should be max(InStormDamageIncrementValue, 1.f)
                                                    AbilitySystemComponent->UpdateActiveGameplayEffectSetByCallerMagnitude(Handle,
                            FGameplayTag(FName(L"SetByCaller.StormCampingDamage")), 1.f); AbilitySystemComponent->UpdateActiveGameplayEffectSetByCallerMagnitude(Handle,
                            FGameplayTag(FName(L"SetByCaller.StormShieldDamage")), 1.f); printf("found\n"); break;
                                            }
                                    }
                            }*/
                        }
                    }
                }
            }
        }
    }
}

struct FVector4 // Size: 0x20
{
public:
    double X; // 0x0 // Size: 0x8
    double Y; // 0x8 // Size: 0x8
    double Z; // 0x10 // Size: 0x8
    double W; // 0x18 // Size: 0x8
};

void UFortGameStateComponent_BattleRoyaleGamePhaseLogic::InitializeSafeZoneLocations()
{
    auto GameState = (AFortGameStateAthena*)UWorld::GetWorld()->GameState;
    auto Playlist = (UFortPlaylistAthena*)GameState->CurrentPlaylistInfo.BasePlaylist;

    if (!Playlist)
        Playlist = (UFortPlaylistAthena*)FindObject<UFortPlaylistAthena>(FConfig::Playlist);

    if (!Playlist)
    {
        BORON_LOG("[Boron][SafeZone] InitializeSafeZoneLocations: no playlist, skipped\n");
        return;
    }

    auto SafeZoneBlacklist = Playlist->SafeZoneLocationBlacklist.Get();

    if (!SafeZoneBlacklist)
        SafeZoneBlacklist = FindObject<UCurveTable>(L"/Game/Athena/Balance/DataTables/AthenaSafeZoneBlacklist.AthenaSafeZoneBlacklist");

    if (!SafeZoneBlacklist)
    {
        BORON_LOG("[Boron][SafeZone] InitializeSafeZoneLocations: no blacklist table, skipped\n");
        return;
    }

    auto& SZBCurve = (TMap<FName, FRealCurve*>&)SafeZoneBlacklist->RowMap;

    TArray<FVector4> BlacklistLocations;

    for (auto& [Key, Curve] : SZBCurve)
    {
        FSimpleCurve* Row = (FSimpleCurve*)Curve;

        if (!Row)
            continue;

        FVector4 Loc{};

        for (auto& Key : Row->Keys)
        {
            if (Key.Time == 0.f)
                Loc.X = Key.Value;
            else if (Key.Time == 1.f)
                Loc.Y = Key.Value;
            else if (Key.Time == 2.f)
                Loc.Z = Key.Value;
            else if (Key.Time == 3.f)
                Loc.W = Key.Value;
        }

        if (Loc.X == 0 && Loc.Y == 0 && Loc.Z == 0 && Loc.W == 0)
            continue;

        BlacklistLocations.Add(Loc);
    }

    auto ZeroVector = FVector(0, 0, 0);
    auto SafeZoneCount = (float)Playlist->LastSafeZoneIndex;

    if (SafeZoneCount == -1)
        SafeZoneCount = GameState->MapInfo->SafeZoneDefinition.Count.Evaluate(0.f);
    else
        SafeZoneCount++;

    auto Center = GameState->MapInfo->GetMapCenter();

    SafeZoneLocations.Clear();
    SafeZoneLocations.Reserve((int)SafeZoneCount);
    SafeZoneLocations.NumElements = (int)SafeZoneCount;

    for (int i = (int)(SafeZoneCount - 1); i >= 0; i--)
    {
        auto Params = GameState->MapInfo->ConstructSafeZoneLocationParams(i, Center, i == SafeZoneCount - 1 ? ZeroVector : SafeZoneLocations[i + 1], i == SafeZoneCount - 1, 0);

        auto Location = GameState->MapInfo->PickSafeZoneLocation(Params, BlacklistLocations);

        SafeZoneLocations[i] = Location;
    }

    ZonePlanner::Apply(SafeZoneLocations);
}

void UFortGameStateComponent_BattleRoyaleGamePhaseLogic::Hook()
{
    if (!GetDefaultObj())
        return;

    Reset_ = FindReset();
    SetGamePhase_ = FindSetGamePhase();

    if (VersionInfo.EngineVersion >= 5.4)
        BORON_LOG("[Boron][PhaseLogic] Reset=0x%llX SetGamePhase=0x%llX HandleMatchHasStarted=0x%llX\n",
               (unsigned long long)Reset_, (unsigned long long)SetGamePhase_, (unsigned long long)FindHandleMatchHasStarted());

    Hooking::Hook(FindHandleMatchHasStarted(), HandleMatchHasStarted, HandleMatchHasStartedOG);
}
