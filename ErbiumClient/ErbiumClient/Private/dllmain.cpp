#include "pch.h"
#include "../../../Erbium/Erbium/Public/Configuration.h"

#include "../Public/Client.h"
#include <thread>
#include <cstdio>

void ForceIris(uintptr_t IrisBool)
{
    Memcury::PE::Address add{ nullptr };

    const auto sizeOfImage = Memcury::PE::GetNTHeaders()->OptionalHeader.SizeOfImage;
    const auto scanBytes = reinterpret_cast<std::uint8_t*>(Memcury::PE::GetModuleBase());

    for (auto i = 0ul; i < sizeOfImage - 5; ++i)
    {
        if (scanBytes[i] == 0x83 || scanBytes[i] == 0x39)
        {
            if (Memcury::PE::Address(&scanBytes[i]).RelativeOffset(2, scanBytes[i] == 0x83).GetAs<void*>() == (void*)IrisBool)
            {
                add = Memcury::PE::Address(&scanBytes[i]);

                Hooking::Patch<uint32_t>(__int64(&scanBytes[i]) + 2, 0x0); // the next bytes will always be greater than 0
            }
        }
    }
}

bool RetFalse()
{
    return false;
}

static uint64_t g_FogRef = 0;

static int DisableLocalFogVolumesInner(uint64_t RefRva)
{
    auto Data = *(int32_t**)(Memcury::PE::GetModuleBase() + RefRva);
    g_FogRef = uint64_t(Data);
    if (!Data)
        return 1;
    if (Data[0] != 1 || Data[1] != 1)
        return 3;
    Data[0] = 0;
    Data[1] = 0;
    return 0;
}

static int DisableLocalFogVolumes(uint64_t RefRva)
{
    int Result = -1;
    __try
    {
        Result = DisableLocalFogVolumesInner(RefRva);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        Result = 4;
    }
    return Result;
}

static HANDLE g_ClientLog = INVALID_HANDLE_VALUE;
static uint64_t g_RdgCrashSite = 0;

static LONG CALLBACK RdgCrashProbe(PEXCEPTION_POINTERS Info)
{
    if (!g_RdgCrashSite || Info->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || uint64_t(Info->ExceptionRecord->ExceptionAddress) != g_RdgCrashSite)
        return EXCEPTION_CONTINUE_SEARCH;
    char Line[512];
    int Len = 0;
    __try
    {
        auto Resource = (uint8_t*)Info->ContextRecord->Rbx;
        auto Name = *(const wchar_t**)(Resource + 8);
        char Narrow[128] = {};
        for (int i = 0; Name && i < 127 && Name[i]; i++)
            Narrow[i] = Name[i] < 128 ? char(Name[i]) : '?';
        auto Desc = (uint32_t*)(Resource + 0x60);
        Len = sprintf_s(Line, "[BoronClient] RDG null alloc: %s desc=%08X %08X %08X %08X %08X %08X %08X %08X\r\n", Narrow, Desc[0], Desc[1], Desc[2], Desc[3], Desc[4], Desc[5], Desc[6], Desc[7]);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        Len = sprintf_s(Line, "[BoronClient] RDG null alloc: unreadable rbx=%llX\r\n", (unsigned long long)Info->ContextRecord->Rbx);
    }
    DWORD Written = 0;
    WriteFile(g_ClientLog, Line, Len, &Written, nullptr);
    FlushFileBuffers(g_ClientLog);
    return EXCEPTION_CONTINUE_SEARCH;
}

void Main()
{
    /*
    AllocConsole();
    FILE* s;
    freopen_s(&s, "CONOUT$", "w", stdout);
    freopen_s(&s, "CONOUT$", "w+", stderr);
    freopen_s(&s, "CONIN$", "r", stdin);
    SetConsoleTitleA("BoronClient");

    */
    HANDLE logFile = CreateFileA("Boron_ClientLogs.txt", GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    
    SDK::Init();

    for (int i = 0; i < 1800 && !UEngine::GetEngine(); i++)
        Sleep(100);

    if (!UEngine::GetEngine())
        return;


        if (wcscmp(FConfig::Playlist, L"/DurianPlaylist/Playlist/Playlist_Durian.Playlist_Durian") == 0);
        FConfig::bEnableIris = false;
        if(wcscmp(FConfig::Playlist, L"/BRPlaylists/Athena/Playlists/Playlist_DefaultSolo.Playlist_DefaultSolo") == 0) // /BRPlaylists/  is teh correct path AND "durian"  doesnt exist on s31 :(
        FConfig::bEnableIris = false;

    // testing
    if (VersionInfo.FortniteVersion == 31.41)
    {
        auto Address = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 48 83 EC ? 48 8B F9 40 32 F6 E8").Get();
        Hooking::InternalHook(Address, RetFalse, 0);

    }

    if (VersionInfo.EngineVersion >= 5.0)
    {
        auto RuntimeOptions = DefaultObjImpl("FortRuntimeOptions");

        if (RuntimeOptions)
        {
            auto bWaitForServerToBeInitializedBeforeTravelingFeatureEnabledOffset = RuntimeOptions->GetOffset("bWaitForServerToBeInitializedBeforeTravelingFeatureEnabled");

            if (bWaitForServerToBeInitializedBeforeTravelingFeatureEnabledOffset != -1)
                *(bool*)(__int64(RuntimeOptions) + bWaitForServerToBeInitializedBeforeTravelingFeatureEnabledOffset) = false;
        }
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"log LogFortUIDirector None"), nullptr);
    }
    if (VersionInfo.EngineVersion >= 5.1)
    {
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"net.AllowEncryption 0"), nullptr);
    }
    if (Offsets::FortniteCL == 39082670)
    {
        g_ClientLog = logFile;
        g_RdgCrashSite = Memcury::PE::GetModuleBase() + 0x1ECEF9D;
        AddVectoredExceptionHandler(1, RdgCrashProbe);
        char Line[128];
        int FogResult = DisableLocalFogVolumes(0x1693DD78);
        int WaterResult = DisableLocalFogVolumes(0x16943728);
        int Len = sprintf_s(Line, "[BoronClient] r.LocalFogVolume off: %d, r.Water.SingleLayer.TiledComposite off: %d\r\n", FogResult, WaterResult);
        DWORD Written = 0;
        WriteFile(logFile, Line, Len, &Written, nullptr);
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

        ForceIris(__int64(IrisBool));

        // UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"net.Iris.UseIrisReplication 1"), nullptr);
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

        if (SlideCVar)
            *SlideCVar = false;
        if (MantleCVar)
        {
            if (VersionInfo.FortniteVersion >= 32)
                *(bool*)MantleCVar = true;
            else
            {
                *MantleCVar = false;
                if (VersionInfo.FortniteVersion >= 29)
                    *(bool*)MantleCVar = true;
            }
        }
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"Fort.MME.TacticalSprint 0"), nullptr);
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"Fort.MME.Hurdle 0"), nullptr);
        UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"Fort.MME.Sliding 0"), nullptr);


        // UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), FString(L"Fort.MME.Clambering 0"), nullptr);
        /*
        auto JoinGate = Memcury::Scanner::FindPattern("48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 48 83 EC ? 48 8B F9 40 32 F6 E8").Get();
        printf("[BoronClient] JoinGate = 0x%llX\n", (unsigned long long)JoinGate);
        if (JoinGate)
        {
            Hooking::Patch<uint16_t>(JoinGate, 0xC031);
            Hooking::Patch<uint8_t>(JoinGate + 2, 0xC3);
            printf("[BoronClient] JoinGate patched -> ret 0 (xor eax,eax; ret)\n");
        }*/
    }

    uint64_t GFSGet = 0, GFSURLByName = 0, GFSChangeState = 0;
    if (Offsets::FortniteCL == 37770125)
        GFSGet = 0x2bacc18, GFSURLByName = 0x189f954, GFSChangeState = 0x189b27c;
    else if (Offsets::FortniteCL == 38202817)
        GFSGet = 0x2cc699c, GFSURLByName = 0x1947598, GFSChangeState = 0x23f5f80;
    else if (Offsets::FortniteCL == 41588354)
        GFSGet = 0x2b9ae48, GFSChangeState = 0x39df52c;

    if (GFSGet && Offsets::FortniteCL == 41588354 && wcsstr(FConfig::Playlist, L"/BlastBerry/Playlists/Playlist_DashBerry"))
    std::thread([GFSGet, GFSChangeState]()
    {
        while (!UWorld::GetWorld())
            Sleep(500);
        Sleep(3000);
        auto Base = Memcury::PE::GetModuleBase();
        auto GFS = ((void* (*)())(Base + GFSGet))();
        alignas(16) FString FileURL = L"file:../../../FortniteGame/Plugins/GameFeatures/f4032749-42c4-7fe9-7fa2-c78076f34f54/f4032749-42c4-7fe9-7fa2-c78076f34f54.uplugin";
        if (GFS)
        {
            alignas(16) uint8_t Done[0x10] = {};
            ((void (*)(void*, FString*, uint8_t, void*))(Base + GFSChangeState))(GFS, &FileURL, 3, Done);
        }
    }).detach();

    if (GFSGet && GFSURLByName && wcsstr(FConfig::Playlist, L"/BlastBerry/Playlists/Playlist_PunchBerry"))
    std::thread([GFSGet, GFSURLByName, GFSChangeState]()
    {
        while (!UWorld::GetWorld())
            Sleep(500);
        Sleep(3000);
        auto Base = Memcury::PE::GetModuleBase();
        auto GFS = ((void* (*)())(Base + GFSGet))();
        struct alignas(16) { const wchar_t* Ptr; int32_t Len; } GFPName{ L"632de27e-4506-41f8-532f-93ac01dc10ca", 36 };
        alignas(16) FString ByName;
        alignas(16) FString FileURL = L"file:../../../FortniteGame/Plugins/GameFeatures/632de27e-4506-41f8-532f-93ac01dc10ca/632de27e-4506-41f8-532f-93ac01dc10ca.uplugin";
        bool bByName = GFS && ((bool (*)(void*, void*, FString*))(Base + GFSURLByName))(GFS, &GFPName, &ByName);
        printf("[BoronClient][Oasis] GFS=%p byName=%d\n", GFS, bByName);
        if (GFS)
        {
            alignas(16) uint8_t Done[0x10] = {};
            ((void (*)(void*, FString*, uint8_t, void*))(Base + GFSChangeState))(GFS, bByName ? &ByName : &FileURL, 3, Done);
        }
    }).detach();

    Client::Init();

    return;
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
