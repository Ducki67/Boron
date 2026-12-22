#include "pch.h"
#include <share.h>
#include "../../Engine/Public/NetDriver.h"
#include "../../Erbium/Plugins/CrashReporter/Public/CrashReporter.h"
#include "../../FortniteGame/Public/FortInventory.h"
#include "../../FortniteGame/Public/FortPlayerControllerAthena.h"
#include "../Public/Configuration.h"
#include "../Public/Finders.h"
#include "../Public/GUI.h"
#include "../Public/Misc.h"
#include "../Public/Utils.h"

#include "../Public/Dumper.h"

#include <chrono>
#include <iostream>
#include <thread>
#include <io.h>
#include <fcntl.h>
#pragma comment(lib, "libcurl/libcurl.lib")
#pragma comment(lib, "libcurl/zlib.lib")
#pragma comment(lib, "Ws2_32.lib")
#pragma comment(lib, "Wldap32.lib")
#pragma comment(lib, "Crypt32.lib")
#pragma comment(lib, "Normaliz.lib")

static void SetupConsoleTee()
{
    if (_fileno(stdout) < 0)
        return;

    HANDLE realConsole = CreateFileA("CONOUT$", GENERIC_WRITE, FILE_SHARE_WRITE | FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);

    HANDLE readPipe = nullptr, writePipe = nullptr;
    SECURITY_ATTRIBUTES sa{ sizeof(sa), nullptr, TRUE };
    if (!CreatePipe(&readPipe, &writePipe, &sa, 1 << 20))
        return;

    int fd = _open_osfhandle((intptr_t)writePipe, _O_TEXT);
    if (fd == -1)
    {
        CloseHandle(readPipe);
        CloseHandle(writePipe);
        return;
    }

    _dup2(fd, _fileno(stdout));
    _dup2(fd, _fileno(stderr));
    setvbuf(stdout, nullptr, _IONBF, 0);
    setvbuf(stderr, nullptr, _IONBF, 0);

    struct TeeContext { HANDLE Read; HANDLE Console; };
    auto ctx = new TeeContext{ readPipe, realConsole };

    CreateThread(nullptr, 0, [](LPVOID param) -> DWORD {
        auto c = (TeeContext*)param;
        HANDLE logFile = CreateFileA("Boron_Console.txt", GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        char buffer[8192];
        DWORD bytesRead = 0;
        while (ReadFile(c->Read, buffer, sizeof(buffer), &bytesRead, nullptr) && bytesRead > 0)
        {
            DWORD written = 0;
            if (c->Console && c->Console != INVALID_HANDLE_VALUE)
                WriteFile(c->Console, buffer, bytesRead, &written, nullptr);
            if (logFile != INVALID_HANDLE_VALUE)
                WriteFile(logFile, buffer, bytesRead, &written, nullptr);
        }
        if (logFile != INVALID_HANDLE_VALUE)
            CloseHandle(logFile);
        return 0;
    }, ctx, 0, nullptr);
}

static uint64_t (*SetHeroLoadoutWeakOG)(void*, void*) = nullptr;
static uint64_t SetHeroLoadoutWeak(void* Component, void* Object)
{
    if (!Object)
        return 0;
    auto Item = TUObjectArray::GetItemByIndex(((UObject*)Object)->Index);
    if (!Item || (Item->GetItemFlags() & 0x10200000))
        return 0;
    return SetHeroLoadoutWeakOG(Component, Object);
}

static void LogBlockedExit(const char* Fn, bool Force, int Code, const wchar_t* CallSite, void* Ret)
{
    auto Rva = (uint64_t)Ret - Memcury::PE::GetModuleBase();
    __try
    {
        printf("[Boron][Exit] blocked %s force=%d code=%d caller=0x%llX callsite=%ls\n", Fn, Force, Code, Rva, CallSite ? CallSite : L"(null)");
    }
    __except (1)
    {
        printf("[Boron][Exit] blocked %s force=%d code=%d caller=0x%llX\n", Fn, Force, Code, Rva);
    }
    fflush(stdout);
}

static void RequestExitBlock(bool Force, const wchar_t* CallSite)
{
    LogBlockedExit("RequestExit", Force, -1, CallSite, _ReturnAddress());
}

static void RequestExitWithStatusBlock(bool Force, uint8_t Code, const wchar_t* CallSite)
{
    LogBlockedExit("RequestExitWithStatus", Force, Code, CallSite, _ReturnAddress());
}

void Main()
{
    if constexpr (!FConfig::bGUI)
        AllocConsole();

    if constexpr (!FConfig::bGUI || !FConfig::bUseStdoutLog)
    {
        if (!FConfig::bGUI || GetConsoleWindow())
        {
            FILE* s;
            freopen_s(&s, "CONOUT$", "w", stdout);
            freopen_s(&s, "CONOUT$", "w+", stderr);
            freopen_s(&s, "CONIN$", "r", stdin);
        }
    }

    if constexpr (FConfig::bSaveConsoleLog && (!FConfig::bUseStdoutLog || !FConfig::bGUI))
        SetupConsoleTee();

    if constexpr (FConfig::bCustomCrashReporter)
        FCrashReporter::Register();

    printf("Initializing SDK...\n");
    SDK::Init();

    if constexpr (FConfig::bGUI)
    {
        if constexpr (FConfig::bUseStdoutLog)
        {
            fflush(stdout);
            FILE* s = _fsopen("stdout.log", "w", _SH_DENYNO);
            if (s)
            {
                const int OutBefore = _fileno(stdout);
                const int ErrBefore = _fileno(stderr);
                FILE* Dummy = nullptr;
                if (OutBefore < 0)
                    freopen_s(&Dummy, "NUL", "w", stdout);
                if (ErrBefore < 0)
                    freopen_s(&Dummy, "NUL", "w", stderr);
                _dup2(_fileno(s), _fileno(stdout));
                _dup2(_fileno(s), _fileno(stderr));
                setvbuf(stdout, nullptr, _IONBF, 0);
                setvbuf(stderr, nullptr, _IONBF, 0);

                static int LogFd = _fileno(s);
                CreateThread(0, 0, [](LPVOID) -> DWORD {
                    const intptr_t Want = _get_osfhandle(LogFd);
                    for (;;)
                    {
                        Sleep(250);
                        fflush(stdout);
                        fflush(stderr);
                        if (_get_osfhandle(_fileno(stdout)) != Want || _get_osfhandle(_fileno(stderr)) != Want)
                        {
                            _dup2(LogFd, _fileno(stdout));
                            _dup2(LogFd, _fileno(stderr));
                        }
                    }
                }, 0, 0, 0);
            }
        }

        CreateThread(0, 0, (LPTHREAD_START_ROUTINE)GUI::Init, 0, 0, 0);
    }

    if (VersionInfo.FortniteVersion >= 33.00)
    {
        auto LobbyWidgetClass = FindClass("FortLobbyWidget");
        auto InLobby = [LobbyWidgetClass]
        {
            for (int32 i = 0; i < TUObjectArray::Num(); i++)
            {
                auto Obj = (UObject*)TUObjectArray::GetObjectByIndex(i);
                if (Obj && Obj->Class && !Obj->IsDefaultObject() && Obj->IsA(LobbyWidgetClass))
                    return true;
            }
            return false;
        };

        if (LobbyWidgetClass && !InLobby())
        {
            BORON_LOG("[Boron][Login] waiting for the host account to finish logging in and reach the lobby\n");
            const auto Start = GetTickCount64();
            auto NextNote = Start + 30000;
            while (!InLobby())
            {
                Sleep(1000);
                if (GetTickCount64() >= NextNote)
                {
                    NextNote += 30000;
                    BORON_LOG("[Boron][Login] still not in the lobby after %llus (if the client shows a login error, the backend is failing a login step)\n", (GetTickCount64() - Start) / 1000);
                }
            }
            BORON_LOG("[Boron][Login] host is in the lobby after %llus, waiting 5s for it to settle\n", (GetTickCount64() - Start) / 1000);
            Sleep(5000);
        }
    }

    if (wcscmp(FConfig::Playlist, L"/DurianPlaylist/Playlist/Playlist_Durian.Playlist_Durian") == 0)
        FConfig::bEnableIris = false;

    if (VersionInfo.EngineVersion >= 5.0)
    {
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"log LogFortUIDirector None"), nullptr);
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"log LogFortUIManager None"), nullptr);
    }
    if (VersionInfo.FortniteVersion == 20.40)
    {
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"log LogSpecialRelevancyHealthComponent None"), nullptr);
    }
    if (VersionInfo.EngineVersion >= 5.4)
    {
        for (auto Category : { L"LogDataTable", L"LogFortCosmetics", L"LogJunoBuildingCosmeticsUI", L"LogSanitizeVehicleGamepadBindings", L"LogFortRatingDataManager",
                               L"LogFortLinkDataManager", L"LogFortQuest", L"LogHotfixManager", L"LogParty", L"LogOnline", L"LogLandscape", L"LogUIActionRouter", L"LogViewport",
                               L"LogCosmeticsGating", L"LogCosmeticsFrameworkLoadouts", L"LogEOSSDK", L"LogTextChat", L"LogDataRegistry" })
            UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString((std::wstring(L"log ") + Category + L" None").c_str()), nullptr);
    }
    if (VersionInfo.EngineVersion >= 5.1)
    {
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"net.AllowEncryption 0"), nullptr);

        auto DefaultCurieGlobals = FindClass("CurieGlobals")->GetDefaultObj();

        if (DefaultCurieGlobals)
        {
            uint32 Offset = DefaultCurieGlobals->GetOffset("bEnableCurie");

            // if (Offset != -1)
            //     *(bool*)(uintptr_t(DefaultCurieGlobals) + Offset) = false;
        }
    }
    if (VersionInfo.EngineVersion >= 5.3 && FConfig::bEnableIris)
    {
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"log LogIris None"), nullptr);
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"log LogIrisRpc None"), nullptr);
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"log LogIrisBridge None"), nullptr);
        /*auto IrisBool = Memcury::Scanner::FindPattern("83 3D ? ? ? ? ? 0F 8E ? ? ? ? 49 8B B9").RelativeOffset(2, 1).Get();
        if (IrisBool)
            *(uint32_t*)IrisBool = true;
        else
        {
            IrisBool = Memcury::Scanner::FindPattern("44 39 25 ? ? ? ? 0F 9F C0 45 84 FF").RelativeOffset(3).Get();

            if (IrisBool)
                *(uint32_t*)IrisBool = true;
        }*/
        auto IrisBool = FindCVar<uint32_t>(L"net.Iris.UseIrisReplication");

        if (IrisBool)
            *IrisBool = true;

        if (VersionInfo.FortniteVersion >= 29)
        {
            auto ReplicationBridgeConfig = UObjectReplicationBridgeConfig::GetDefaultObj();

            auto FortInventoryName = FName(L"/Script/FortniteGame.FortInventory");
            auto FortWeaponName = FName(L"/Script/FortniteGame.FortWeapon");
            bool clearedInv = false;
            int clearedExtra = 0;
            int cfgN = ReplicationBridgeConfig ? ReplicationBridgeConfig->FilterConfigs.Num() : -1;
            for (int i = 0; i < cfgN; i++)
            {
                auto& FilterConfig = ReplicationBridgeConfig->FilterConfigs.Get(i, FObjectReplicationBridgeFilterConfig::Size());

                if (FilterConfig.ClassName == FortInventoryName)
                {
                    FilterConfig.DynamicFilterName = FName(0);
                    clearedInv = true;
                    continue;
                }

                // CH5: pickups replicate fine for ~1-2s then become impossible to interact with
                // (drop+grab instantly works; floor/chest/ammo loot never does). Dormancy was ruled
                // out, so dump every dynamic filter and clear the ones covering pickups/loot — a
                // dynamically-filtered pickup stops replicating and the client can't complete pickup.
                if (VersionInfo.EngineVersion >= 5.4)
                {
                    auto cls = FilterConfig.ClassName.ToString();
                    BORON_LOG("[Boron][Iris] filter[%d] class=%s dyn=%s\n", i, cls.c_str(), FilterConfig.DynamicFilterName.ToString().c_str());

                    if (strstr(cls.c_str(), "Pickup") || strstr(cls.c_str(), "LootTier") || strstr(cls.c_str(), "SearchableContainer") || FilterConfig.ClassName == FortWeaponName)
                    {
                        FilterConfig.DynamicFilterName = FName(0);
                        clearedExtra++;
                        BORON_LOG("[Boron][Iris]   -> CLEARED filter on %s\n", cls.c_str());
                    }
                }
            }
            BORON_LOG("[Boron][Iris] filters: configs=%d clearedInventory=%d clearedPickupLike=%d\n", cfgN, clearedInv, clearedExtra);
        }
        // UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"net.Iris.UseIrisReplication 1"), nullptr);
    }
    if (VersionInfo.FortniteVersion == 31.41)
    {
        auto Target = (uint8_t*)((uint64_t)GetModuleHandleW(nullptr) + 0x1F34640);
        DWORD og = 0;

        BORON_LOG("[Boron][EquipPatch] target=%p bytes=%02X %02X %02X %02X %02X\n",
               (void*)Target, Target[0], Target[1], Target[2], Target[3], Target[4]);

        if (VirtualProtect(Target, 3, PAGE_EXECUTE_READWRITE, &og))
        {
            Target[0] = 0x31;
            Target[1] = 0xC0;
            Target[2] = 0xC3;
            VirtualProtect(Target, 3, og, &og);
            BORON_LOG("[Boron][EquipPatch] patched rva 0x1F34640 -> xor eax,eax ; ret\n");
        }
        else
            printf("[Boron][EquipPatch] VirtualProtect FAILED err=%lu\n", GetLastError());
    }
    if (VersionInfo.EngineVersion >= 5.4)
    {
        // sprint fix
        auto SprintCVar = FindCVar<uint32_t>(L"Fort.MME.TacticalSprint");
        auto HurdleCVar = FindCVar<uint32_t>(L"Fort.MME.Hurdle");
        auto SlideCVar = FindCVar<uint32_t>(L"Fort.MME.Sliding");
        auto MantleCVar = FindCVar<uint32_t>(L"Fort.MME.Clambering");

        // if (SprintCVar)
        //     *SprintCVar = false;

        // if (HurdleCVar)
        //     *HurdleCVar = false;

        // if (SprintCVar)
        //     *SprintCVar = false;

        // if (HurdleCVar)
        //     *HurdleCVar = false;

        if (SlideCVar)
            *SlideCVar = false;

        if (MantleCVar)
            *MantleCVar = false;
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"Fort.MME.TacticalSprint 0"), nullptr);
        // UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"Fort.MME.Hurdle 0"), nullptr);
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"Fort.MME.Sliding 0"), nullptr);
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"Fort.MME.Clambering 0"), nullptr);

        static const wchar_t* NoisyCategories[] = {
            L"log LogDataTable off",
            L"log LogFortCosmetics off",
            L"log LogLivingWorldManager off",
            L"log LogFortCurieSpatialManager off",
            L"log LogJunoBuildingCosmeticsUI off",
            L"log LogPhysics off",
            L"log LogSanitizeVehicleGamepadBindings off",
            L"log LogFortLinkDataManager off",
            L"log LogFort off",
        };

        for (auto Category : NoisyCategories)
            UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(Category), nullptr);

        static const wchar_t* StreamingBudget[] = {
            L"s.AsyncLoadingTimeLimit 16",
            L"s.AsyncLoadingUseFullTimeLimit 1",
            L"s.PriorityAsyncLoadingExtraTime 40",
            L"s.LevelStreamingActorsUpdateTimeLimit 8",
            L"s.UnregisterComponentsTimeLimit 8",
            L"s.MaxIncomingRequestsToStall 0",
            L"s.MaxReadyRequestsToStallMB 0",
            L"s.OnlyProcessRequiredPackagesWhenSyncLoading 1",
            L"s.StreamableFlushAllAsyncLoadRequestsOnWait 0",
            L"s.World.ForceFlushAllAsyncLoadsDuringLevelStreaming 0",
            L"wp.Runtime.BlockOnSlowStreaming 0",
            L"s.AdaptiveAddToWorld.Enabled 1",
            L"s.AllowLevelRequestsWhileAsyncLoadingInMatch 1",
            L"wp.Runtime.UpdateStreamingStateTimeLimit 8",

            L"wp.Runtime.EnableServerStreaming 1",
            L"wp.Runtime.EnableServerStreamingOut 1",
        };

        for (auto Command : StreamingBudget)
            UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(Command), nullptr);

        static const wchar_t* StreamingProbe[] = {
            L"s.OnlyProcessRequiredPackagesWhenSyncLoading",
            L"s.StreamableFlushAllAsyncLoadRequestsOnWait",
            L"s.World.ForceFlushAllAsyncLoadsDuringLevelStreaming",
            L"wp.Runtime.BlockOnSlowStreaming",
            L"s.AdaptiveAddToWorld.Enabled",
            L"s.AllowLevelRequestsWhileAsyncLoadingInMatch",
            L"wp.Runtime.UpdateStreamingStateTimeLimit",
            L"wp.Runtime.EnableServerStreaming",
            L"wp.Runtime.EnableServerStreamingOut",
            L"s.AsyncLoadingThreadEnabled",
            L"s.EventDrivenLoaderEnabled",
            L"s.UseBackgroundLevelStreaming",
        };

        BORON_LOG("[Boron][Streaming] cvar readback follows\n");

        for (auto Probe : StreamingProbe)
            UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(Probe), nullptr);
    }
    UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"log LogSpecialEventScript VeryVerbose"), nullptr);

#ifdef CLIENT
    Misc::InitClient();

    return;
#endif

    if constexpr (DiscordWebhookConfig::WebhookURL && *DiscordWebhookConfig::WebhookURL)
        curl_global_init(CURL_GLOBAL_ALL);

    sprintf_s(GUI::windowTitle,
              VersionInfo.EngineVersion >= 5.0 ? "Boron (FN %.2f, UE %.1f): Setting up"
                                               : (VersionInfo.FortniteVersion >= 5.00 || VersionInfo.FortniteVersion < 1.2 ? "Boron (FN %.2f, UE %.2f): Setting up" : "Boron (FN %.1f, UE %.2f): Setting up"),
              VersionInfo.FortniteVersion, VersionInfo.EngineVersion);
    SetConsoleTitleA(GUI::windowTitle);

    // if constexpr (!FConfiguration::bGUI)
    //     Sleep(2000);

    printf("Hooking & finding offsets... (this may take a while)\n");

    FindNullsAndRetTrues();

    for (auto& NullFunc : NullFuncs)
        if (NullFunc != 0)
        {
            Hooking::Patch<uint8_t>(NullFunc, 0xc3);
        }

    for (auto& RetTrueFunc : RetTrueFuncs)
    {
        if (RetTrueFunc == 0)
            continue;

        Hooking::Patch<uint32_t>(RetTrueFunc, 0xc0ffc031);
        Hooking::Patch<uint8_t>(RetTrueFunc + 4, 0xc3);
    }

    if (Offsets::FortniteCL == 38202817)
    {
        auto Base = Memcury::PE::GetModuleBase();

        for (uint64_t Rva : { 0x537F4A0ull, 0x4336BACull, 0x27B3958ull, 0x27B3598ull, 0x1D91EECull, 0x2C7D6F0ull, 0x1BED9A8ull, 0x2C7736Cull, 0x3E2C464ull, 0x2C78CDCull,
                              0x27306ACull, 0xAF29848ull, 0x19D7D70ull, 0x2CAF22Cull, 0x2CB06C8ull, 0x9B2A080ull, 0x6D3E210ull, 0xC6A3B28ull })
            Hooking::Patch<uint8_t>(Base + Rva, 0xC3);

        Hooking::Patch<uint8_t>(Base + 0x338C8F8, 0x01);
        Hooking::Patch<uint8_t>(Base + 0x721A50C, 0xEB);
        Hooking::Patch<uint8_t>(Base + 0x3E6E09D, 0xEB);
        Hooking::Patch<uint32_t>(Base + 0x7C86D88, 0xC0FFC031);
        Hooking::Patch<uint8_t>(Base + 0x7C86D8C, 0xC3);
        printf("[Boron][3211] applied Remix 32.11 crash patches\n");
    }

    if (Offsets::Is3300())
    {
        auto Base = Memcury::PE::GetModuleBase();
        if (Offsets::Cl3300(0x442A8F8))
            Hooking::Patch<uint8_t>(Base + Offsets::Cl3300(0x442A8F8), 0xC3);
        if (Offsets::Cl3300(0x442A884))
            Hooking::Patch<uint8_t>(Base + Offsets::Cl3300(0x442A884), 0xC3);
        if (Offsets::Cl3300(0x54B31F0))
            Hooking::Patch<uint8_t>(Base + Offsets::Cl3300(0x54B31F0), 0xC3);
        if (Offsets::Cl3300(0x31A0C7A))
            Hooking::Patch<uint8_t>(Base + Offsets::Cl3300(0x31A0C7A), 0xEB);
        if (Offsets::Cl3300(0x2DD27A8))
            Hooking::Hook(Base + Offsets::Cl3300(0x2DD27A8), SetHeroLoadoutWeak, SetHeroLoadoutWeakOG);
    }

    struct FExitRvas { uint32_t CL; uint64_t RequestExit; uint64_t RequestExitWithStatus; };
    static constexpr FExitRvas S30ExitRvas[] = {
        { 34184790, 0x3AEDFEC, 0x3AEE060 },
        { 34891016, 0x3C00254, 0x3C002C8 },
        { 35447195, 0x3DDC3B8, 0x3DDC42C },
        { 35815136, 0x3DF0680, 0x3DF06F4 },
        { 36253989, 0x3E7F250, 0x3E7F2C4 },
        { 36348034, 0x3E877F4, 0x3E87868 },
        { 36874825, 0x3F7F5CC, 0x3F7F640 },
        { 37076506, 0x3F2709C, 0x3F27110 },
    };
    for (const FExitRvas& Entry : S30ExitRvas)
    {
        if (Offsets::FortniteCL != Entry.CL)
            continue;
        auto Base = Memcury::PE::GetModuleBase();
        Hooking::Hook(Base + Entry.RequestExit, RequestExitBlock);
        Hooking::Hook(Base + Entry.RequestExitWithStatus, RequestExitWithStatusBlock);
        BORON_LOG_ON("[Boron][S30] RequestExit hooked for CL %u\n", Entry.CL);
    }

    if (Offsets::FortniteCL == 39768313)
    {
        auto Base = Memcury::PE::GetModuleBase();
        Hooking::Patch<uint8_t>(Base + 0x5121944, 0xC3);
        Hooking::Patch<uint8_t>(Base + 0x51217C4, 0xC3);
        Hooking::Patch<uint8_t>(Base + 0x69DD970, 0xC3);
        Hooking::Patch<uint8_t>(Base + 0x52F96EF, 0xEB);
        BORON_LOG("[Boron][3330] RequestExit patched\n");
    }

    if (Offsets::FortniteCL == 41753727)
    {
        auto Base = Memcury::PE::GetModuleBase();
        Hooking::Patch<uint8_t>(Base + 0x5B8DF74, 0xC3);
        Hooking::Patch<uint8_t>(Base + 0x5B8DDE8, 0xC3);
        Hooking::Patch<uint8_t>(Base + 0x76074E0, 0xC3);
        Hooking::Patch<uint8_t>(Base + 0x3E880F8, 0xEB);
        Hooking::Patch<uint8_t>(Base + 0x3E9C36C, 0xC3);
        for (uint64_t Rva : { 0xDBCBC58ull, 0xDBCBF54ull })
        {
            Hooking::Patch<uint32_t>(Base + Rva, 0xC0FFC031);
            Hooking::Patch<uint8_t>(Base + Rva + 4, 0xC3);
        }
        BORON_LOG("[Boron][3440] RequestExit patched\n");
    }

    if (Offsets::FortniteCL == 41588354)
    {
        auto Base = Memcury::PE::GetModuleBase();
        Hooking::Patch<uint8_t>(Base + 0x556A8DC, 0xC3);
        Hooking::Patch<uint8_t>(Base + 0x556A75C, 0xC3);
        Hooking::Patch<uint8_t>(Base + 0x6E7B6C0, 0xC3);
        Hooking::Patch<uint8_t>(Base + 0x39F78F7, 0xEB);
        Hooking::Patch<uint8_t>(Base + 0x3ACAFE4, 0xC3);
        for (uint64_t Rva : { 0xD24C5D0ull, 0xD24C8A8ull })
        {
            Hooking::Patch<uint32_t>(Base + Rva, 0xC0FFC031);
            Hooking::Patch<uint8_t>(Base + Rva + 4, 0xC3);
        }
    }

    auto SpawnTrackingGate = FindSpawnActorTrackingGate();
    if (SpawnTrackingGate)
    {
        auto Base = (uint64_t)GetModuleHandleW(nullptr);
        auto Flag = (uint8_t*)(SpawnTrackingGate + 7 + *(int32_t*)(SpawnTrackingGate + 2));
        BORON_LOG("[Boron][SpawnGate] gate=%llX flag=%llX value=%u\n",
               (unsigned long long)(SpawnTrackingGate - Base), (unsigned long long)((uint64_t)Flag - Base), (unsigned)*Flag);

        if (*Flag == 1)
        {
            auto Jne = SpawnTrackingGate + 7;
            auto Rel = *(int32_t*)(Jne + 2);
            Hooking::Patch<uint8_t>(Jne, 0xE9);
            Hooking::Patch<uint32_t>(Jne + 1, (uint32_t)(Rel + 1));
            Hooking::Patch<uint8_t>(Jne + 5, 0x90);
            BORON_LOG("[Boron][SpawnGate] forced skip of uninitialised spawn-tracking block\n");
        }
    }
    auto GameSessionPatch = FindGameSessionPatch();
    if (GameSessionPatch)
        Hooking::Patch<uint8_t>(GameSessionPatch, 0x85);

    for (auto& HookFunc : _HookFuncs)
        HookFunc();

    auto GIsClientAddr = FindGIsClient();
    auto GIsServerAddr = FindGIsServer();
    if (Offsets::FortniteCL == 38202817)
    {
        GIsClientAddr = Memcury::PE::GetModuleBase() + 0x12D4E1CA;
        GIsServerAddr = Memcury::PE::GetModuleBase() + 0x12D4E166;
    }
    else if (Offsets::Is3300())
    {
        GIsClientAddr = Memcury::PE::GetModuleBase() + Offsets::Cl3300(0x135956C9);
        GIsServerAddr = Memcury::PE::GetModuleBase() + Offsets::Cl3300(0x13595659);
    }
    else if (Offsets::FortniteCL == 39768313)
    {
        GIsClientAddr = Memcury::PE::GetModuleBase() + 0x161B4DE9;
        GIsServerAddr = Memcury::PE::GetModuleBase() + 0x161B4D72;
    }
    else if (Offsets::FortniteCL == 41753727)
    {
        GIsClientAddr = Memcury::PE::GetModuleBase() + 0x17691C69;
        GIsServerAddr = Memcury::PE::GetModuleBase() + 0x17691BED;
    }
    else if (Offsets::FortniteCL == 41588354)
    {
        GIsClientAddr = Memcury::PE::GetModuleBase() + 0x16C0E2D9;
        GIsServerAddr = Memcury::PE::GetModuleBase() + 0x16C0E25E;
    }
    BORON_LOG("[Boron] GIsClient=0x%llX GIsServer=0x%llX (FN %.2f)\n",
           (unsigned long long)GIsClientAddr, (unsigned long long)GIsServerAddr, VersionInfo.FortniteVersion);

    if (GIsClientAddr)
        *(bool*)GIsClientAddr = false;
    else
        printf("[Boron] WARNING: GIsClient not found -- skipping (add a signature in Finders.cpp)\n");

    if (VersionInfo.EngineVersion > 4.20) // 3.6 and below have a crash on ALandscapeProxy
    {
        if (GIsServerAddr)
            *(bool*)GIsServerAddr = true;
        else
            printf("[Boron] WARNING: GIsServer not found -- skipping (add a signature in Finders.cpp)\n");
    }

    srand((uint32_t)time(0));

    UWorld::GetWorld()->OwningGameInstance->LocalPlayers.Remove(0);
    const wchar_t* terrainOpen = L"open Athena_Terrain";
    bool bDeferOpen = false;

    uint64_t GFSGet = 0, GFSURLByName = 0, GFSChangeState = 0;
    if (Offsets::FortniteCL == 37770125)
    {
        GFSGet = 0x2bacc18;
        GFSURLByName = 0x189f954;
        GFSChangeState = 0x189b27c;
    }
    else if (Offsets::FortniteCL == 38202817)
    {
        GFSGet = 0x2cc699c;
        GFSURLByName = 0x1947598;
        GFSChangeState = 0x23f5f80;
    }
    else if (Offsets::Is3300())
    {
        GFSGet = Offsets::Cl3300(0x2C5ABEC);
        GFSChangeState = Offsets::Cl3300(0x3A44A1C);
    }
    else if (Offsets::FortniteCL == 39768313)
    {
        GFSGet = 0x3541bd8;
        GFSURLByName = 0x1f84d4c;
        GFSChangeState = 0x4610898;
    }
    else if (Offsets::FortniteCL == 41753727)
    {
        GFSGet = 0x3e87200;
        GFSChangeState = 0x2c805c8;
    }
    else if (Offsets::FortniteCL == 41588354)
    {
        GFSGet = 0x2b9ae48;
        GFSChangeState = 0x39df52c;
    }

    if (GFSGet)
    {
        auto Base = Memcury::PE::GetModuleBase();
        auto GFS = ((void* (*)())(Base + GFSGet))();
        if (GFS)
        {
            alignas(16) FString DoorBashURL = L"file:../../../FortniteGame/Plugins/GameFeatures/DoorBashContent/DoorBashContent.uplugin";
            alignas(16) uint8_t Done[0x10] = {};
            ((void (*)(void*, FString*, uint8_t, void*))(Base + GFSChangeState))(GFS, &DoorBashURL, 3, Done);
            BORON_LOG("[Boron][DoorBash] activated DoorBashContent GFP\n");

            if (Offsets::FortniteCL == 39768313)
            {
                alignas(16) FString SimpleEditURL = L"file:../../../FortniteGame/Plugins/GameFeatures/SimpleEdit/SimpleEdit.uplugin";
                alignas(16) uint8_t SimpleEditDone[0x10] = {};
                ((void (*)(void*, FString*, uint8_t, void*))(Base + GFSChangeState))(GFS, &SimpleEditURL, 3, SimpleEditDone);
                BORON_LOG("[Boron][SimpleEdit] activated SimpleEdit GFP\n");
            }

            if (Offsets::Is3300())
            {
                static const wchar_t* ArenaPlugins[] = {
                    L"file:../../../FortniteGame/Plugins/GameFeatures/MidMatchObjectivesGameplay/MidMatchObjectivesGameplay.uplugin",
                    L"file:../../../FortniteGame/Plugins/GameFeatures/FirePetal_WanderingBoss/FirePetal_WanderingBoss.uplugin",
                    L"file:../../../FortniteGame/Plugins/GameFeatures/DemonArenaGameplay/DemonArenaGameplay.uplugin",
                };
                for (auto URL : ArenaPlugins)
                {
                    alignas(16) FString PluginURL = URL;
                    alignas(16) uint8_t PluginDone[0x10] = {};
                    ((void (*)(void*, FString*, uint8_t, void*))(Base + GFSChangeState))(GFS, &PluginURL, 3, PluginDone);
                }

                if (Offsets::FortniteCL == 40567068 || Offsets::FortniteCL == 40965447)
                {
                    for (auto Plugin : { L"MovementModeExtensionHelpers", L"TacticalSprintGame", L"ClamberingContent", L"Sliding", L"SlideImpulse" })
                    {
                        struct alignas(16) { const wchar_t* Ptr; int32_t Len; } View{ Plugin, (int32_t)wcslen(Plugin) };
                        alignas(16) FString PluginURL;
                        bool bResolved = ((bool (*)(void*, void*, FString*))(Base + Offsets::Cl3300(0x19F88A4)))(GFS, &View, &PluginURL);
                        alignas(16) uint8_t PluginDone[0x10] = {};
                        if (bResolved)
                            ((void (*)(void*, FString*, uint8_t, void*))(Base + GFSChangeState))(GFS, &PluginURL, 3, PluginDone);
                        BORON_LOG("[Boron][MoveGFP] %ls resolved=%d requested=%d\n", Plugin, (int)bResolved, (int)bResolved);
                    }
                }

                if (Offsets::FortniteCL == 39082670)
                {
                    alignas(16) FString SourForkURL = L"file:../../../FortniteGame/Plugins/GameFeatures/SourFork/SourFork.uplugin";
                    alignas(16) uint8_t SourForkDone[0x10] = {};
                    ((void (*)(void*, FString*, uint8_t, void*))(Base + GFSChangeState))(GFS, &SourForkURL, 3, SourForkDone);
                    BORON_LOG("[Boron][Godzilla] activated SourFork GFP\n");
                }
            }

            if (Offsets::IsSeason34())
            {
                alignas(16) FString ClamberURL = L"file:../../../FortniteGame/Plugins/GameFeatures/ClamberingContent/ClamberingContent.uplugin";
                alignas(16) uint8_t ClamberDone[0x10] = {};
                ((void (*)(void*, FString*, uint8_t, void*))(Base + GFSChangeState))(GFS, &ClamberURL, 3, ClamberDone);
                BORON_LOG("[Boron][Clamber] activated ClamberingContent GFP\n");

                GUI::RunOnGameThread([Base, GFSGet, GFSChangeState]
                {
                    auto GTGFS = ((void* (*)())(Base + GFSGet))();
                    if (!GTGFS)
                        return;
                    static FString DualWieldURL = L"file:../../../FortniteGame/Plugins/GameFeatures/DualWielding/DualWielding.uplugin";
                    alignas(16) static uint8_t DualWieldDone[0x10] = {};
                    ((void (*)(void*, FString*, uint8_t, void*))(Base + GFSChangeState))(GTGFS, &DualWieldURL, 3, DualWieldDone);
                    BORON_LOG("[Boron][DualWield] activated DualWielding GFP\n");
                });
            }
        }
    }

#ifdef MANUAL_SERVER_SETUP
    if constexpr (FConfig::bGUI)
    {
        BORON_LOG("[Boron][Setup] waiting for Setup server in the GUI\n");
        while (!GUI::bServerSetupRequested)
            Sleep(100);
        BORON_LOG("[Boron][Setup] starting with playlist %ls\n", FConfig::Playlist);
    }
#endif
    if (VersionInfo.FortniteVersion < 31.0 && wcsncmp(FConfig::Playlist, L"/BRPlaylists/", 13) == 0)
    {
        std::wstring Fixed = std::wstring(L"/Game/") + (FConfig::Playlist + 13);
        wcscpy_s(FConfig::Playlist, Fixed.c_str());
        BORON_LOG("[Boron][Setup] pre-31 build: playlist path -> %ls\n", FConfig::Playlist);
    }

    if (wcsstr(FConfig::Playlist, L"/MoleGame/Playlists/Playlist_MoleGame"))
    {
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"Mole.WorstCasePlayerCount 1"), nullptr);
        terrainOpen = L"open Mole_UnderBase_Parent";
    }
    else if (VersionInfo.FortniteVersion >= 12.00 && wcsstr(FConfig::Playlist, L"/Game/Athena/Playlists/Creative/Playlist_PlaygroundV2.Playlist_PlaygroundV2"))
        terrainOpen = L"open Creative_NoApollo_Terrain";
    

    else if (VersionInfo.FortniteVersion >= 30.20 && wcsstr(FConfig::Playlist, L"/BlastBerry/Playlists/Playlist_BlastBerry"))
        terrainOpen = L"open BlastBerry_Terrain";

    // forgot to update thsi shit
    else if (VersionInfo.FortniteVersion >= 31.00 && wcsstr(FConfig::Playlist, L"/BlastBerry/Playlists/Playlist_Sunflower"))
        terrainOpen = L"open BlastBerry_Terrain";
    else if (GFSGet && Offsets::FortniteCL == 41588354 && wcsstr(FConfig::Playlist, L"/BlastBerry/Playlists/Playlist_DashBerry"))
    {
        auto Base = Memcury::PE::GetModuleBase();
        auto GFS = ((void* (*)())(Base + GFSGet))();
        alignas(16) FString FileURL = L"file:../../../FortniteGame/Plugins/GameFeatures/f4032749-42c4-7fe9-7fa2-c78076f34f54/f4032749-42c4-7fe9-7fa2-c78076f34f54.uplugin";
        if (GFS)
        {
            alignas(16) uint8_t Done[0x10] = {};
            ((void (*)(void*, FString*, uint8_t, void*))(Base + GFSChangeState))(GFS, &FileURL, 3, Done);
        }
        Sleep(8000);
        terrainOpen = L"open /f4032749-42c4-7fe9-7fa2-c78076f34f54/DashBerry?game=/Game/Athena/Athena_GameMode.Athena_GameMode_C";
        bDeferOpen = true;
    }
    else if (GFSGet && wcsstr(FConfig::Playlist, L"/BlastBerry/Playlists/Playlist_PunchBerry")) // 32.00 and 32.11 used here btw!!
    {
        auto Base = Memcury::PE::GetModuleBase();
        auto GFS = ((void* (*)())(Base + GFSGet))();
        struct alignas(16) { const wchar_t* Ptr; int32_t Len; } GFPName{ L"632de27e-4506-41f8-532f-93ac01dc10ca", 36 };
        alignas(16) FString ByName;
        alignas(16) FString FileURL = L"file:../../../FortniteGame/Plugins/GameFeatures/632de27e-4506-41f8-532f-93ac01dc10ca/632de27e-4506-41f8-532f-93ac01dc10ca.uplugin";
        bool bByName = GFS && GFSURLByName && ((bool (*)(void*, void*, FString*))(Base + GFSURLByName))(GFS, &GFPName, &ByName);
        BORON_LOG("[Boron][Oasis] GFS=%p byName=%d\n", GFS, bByName);
        if (GFS)
        {
            alignas(16) uint8_t Done[0x10] = {};
            ((void (*)(void*, FString*, uint8_t, void*))(Base + GFSChangeState))(GFS, bByName ? &ByName : &FileURL, 3, Done);
        }
        Sleep(8000);
        terrainOpen = L"open /632de27e-4506-41f8-532f-93ac01dc10ca/Maps/PunchBerry_Terrain?game=/Game/Athena/Athena_GameMode.Athena_GameMode_C";
        bDeferOpen = true;
    }
    else if (VersionInfo.FortniteVersion >= 32.10 && wcsstr(FConfig::Playlist, L"/BlastBerry/Playlists/Playlist_PunchBerry"))
        terrainOpen = L"open PunchBerry_Terrain";
    else if (VersionInfo.FortniteVersion >= 34.20 && wcsstr(FConfig::Playlist, L"/FigmentPlaylists/"))
        terrainOpen = L"open /Figment_S03_Map/Athena_Terrain_S03"; //s3 OG mode terrain
    else if (VersionInfo.FortniteVersion >= 33.30 && wcsstr(FConfig::Playlist, L"/FigmentPlaylists/"))
        terrainOpen = L"open /Figment_S02_Map/Athena_Terrain_S02"; // s3 OG mode terrain
    else if (VersionInfo.FortniteVersion >= 33.00 && wcsstr(FConfig::Playlist, L"/FigmentPlaylists/"))
        terrainOpen = L"open /Figment_S01_Map/Athena_Terrain_S01"; // s1 OG mode terrain
    /*
     else if (VersionInfo.FortniteVersion == 32.00 && wcsstr(FConfig::Playlist, L"/BlastBerry/Playlists/Playlist_PunchBerrySolo.Playlist_PunchBerrySolo"))
        terrainOpen = L"open PunchBerry_Terrain";*/
    else
    {
        if (VersionInfo.FortniteVersion >= 27.00)
        {
            if (VersionInfo.FortniteVersion >= 33.00)
                terrainOpen = L"open Hermes_Terrain";
            else if (VersionInfo.FortniteVersion >= 32.00 && VersionInfo.FortniteVersion < 33.00)
                terrainOpen = L"open Apollo_Terrain_Retro";
            else if (VersionInfo.FortniteVersion >= 28.00)
                terrainOpen = L"open Helios_Terrain";
        }
        else if (VersionInfo.FortniteVersion >= 23.00)
            terrainOpen = L"open Asteria_Terrain";
        else if (VersionInfo.FortniteVersion >= 19.00)
            terrainOpen = L"open Artemis_Terrain";
        else if (VersionInfo.FortniteVersion >= 11.00)
            terrainOpen = L"open Apollo_Terrain";
    }

    GUI::RunOnGameThread([] { DumpIfNeeded(); });


    if (Offsets::IsItemShape34())
        bDeferOpen = true;

    if (!bDeferOpen)
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(terrainOpen), nullptr);

    auto EncryptionPatch = FindEncryptionPatch();
    if (EncryptionPatch)
        Hooking::Patch<uint8_t>(EncryptionPatch, 0x74);
    else
    {
        // UE5.4+ (30.20/31.41/32.11) inlined the encryption check so the byte-patch sigs miss.
        // net.AllowEncryption 0 disables encryption engine-wide and is version-agnostic (same job).
        printf("Encryption byte-patch not found, falling back to net.AllowEncryption 0 (UE5.4+)\n");
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"net.AllowEncryption 0"), nullptr);
    }

    if (VersionInfo.FortniteVersion >= 32)
    {
        auto WeaponMetaSound = FindCVar<bool>(L"Fort.Rollback.EnableWeaponMetaSoundParameterPack");
        auto KeepSlideMomentum = FindCVar<bool>(L"Fort.CharacterMovement.KeepMovingPlatformMomentumWhenLandingInSlide");
        BORON_LOG("[Boron][Init] WeaponMetaSound=%p(%d) KeepSlideMomentum=%p(%d)\n", WeaponMetaSound, WeaponMetaSound ? *WeaponMetaSound : -1, KeepSlideMomentum, KeepSlideMomentum ? *KeepSlideMomentum : -1);
        if (WeaponMetaSound)
            *WeaponMetaSound = false;
        if (KeepSlideMomentum)
            *KeepSlideMomentum = false;
        auto RootMotionPreventsClamber = FindCVar<bool>(L"Clambering.RootMotionPreventsStart");
        BORON_LOG("[Boron][Init] RootMotionPreventsClamber=%p(%d)\n", RootMotionPreventsClamber, RootMotionPreventsClamber ? *RootMotionPreventsClamber : -1);
        if (RootMotionPreventsClamber)
            *RootMotionPreventsClamber = false;
    }

    for (auto& HookFunc : _PostLoadHookFuncs)
        HookFunc();

    Misc::bHookedAll = true;

    if (bDeferOpen)
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(terrainOpen), nullptr);
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved)
{
    switch (ul_reason_for_call)
    {
    case DLL_PROCESS_ATTACH:
        std::thread(Main).detach();
    case DLL_THREAD_ATTACH:
    case DLL_THREAD_DETACH:
    case DLL_PROCESS_DETACH:
        break;
    }
    return TRUE;
}
