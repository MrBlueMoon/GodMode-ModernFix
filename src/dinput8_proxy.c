#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>

#define MAX_CORES 4
#define CORE_MASK ((DWORD_PTR)0x0F)

#define MAKE_PROXY(name) \
    static FARPROC g_fp_##name = NULL; \
    __declspec(naked) void Proxy_##name(void) { __asm { jmp dword ptr [g_fp_##name] } } \
    __pragma(comment(linker, "/export:" #name "=_Proxy_" #name))

MAKE_PROXY(DirectInput8Create)
MAKE_PROXY(DllCanUnloadNow)
MAKE_PROXY(DllGetClassObject)
MAKE_PROXY(DllRegisterServer)
MAKE_PROXY(DllUnregisterServer)
MAKE_PROXY(GetdfDIJoystick)

typedef VOID (WINAPI *PFN_GETSYSTEMINFO)(LPSYSTEM_INFO);
typedef BOOL (WINAPI *PFN_GETPROCESSAFFINITYMASK)(HANDLE, PDWORD_PTR, PDWORD_PTR);

static PFN_GETSYSTEMINFO g_origGetSystemInfo = NULL;
static PFN_GETSYSTEMINFO g_origGetNativeSystemInfo = NULL;
static PFN_GETPROCESSAFFINITYMASK g_origGetProcessAffinityMask = NULL;

static BOOL IsReadable(LPCVOID addr, SIZE_T len) {
    MEMORY_BASIC_INFORMATION mbi;
    DWORD p;
    if (!addr || (ULONG_PTR)addr < 0x10000) return FALSE;
    if (VirtualQuery(addr, &mbi, sizeof(mbi)) != sizeof(mbi)) return FALSE;
    if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS))) return FALSE;
    p = mbi.Protect & 0xFF;
    if (p != PAGE_READONLY && p != PAGE_READWRITE && p != PAGE_WRITECOPY &&
        p != PAGE_EXECUTE_READ && p != PAGE_EXECUTE_READWRITE && p != PAGE_EXECUTE_WRITECOPY)
        return FALSE;
    return ((ULONG_PTR)addr + len) <= ((ULONG_PTR)mbi.BaseAddress + mbi.RegionSize);
}

static void LoadRealDInput8(void) {
    char sysPath[MAX_PATH];
    HMODULE hReal;
    GetSystemDirectoryA(sysPath, MAX_PATH);
    strncat(sysPath, "\\dinput8.dll", MAX_PATH - strlen(sysPath) - 1);
    hReal = LoadLibraryA(sysPath);
    if (!hReal) return;

#define RESOLVE(name) g_fp_##name = GetProcAddress(hReal, #name)
    RESOLVE(DirectInput8Create);
    RESOLVE(DllCanUnloadNow);
    RESOLVE(DllGetClassObject);
    RESOLVE(DllRegisterServer);
    RESOLVE(DllUnregisterServer);
    RESOLVE(GetdfDIJoystick);
#undef RESOLVE
}

static VOID ClampSystemInfo(LPSYSTEM_INFO lpSystemInfo) {
    if (!lpSystemInfo) return;
    if (lpSystemInfo->dwNumberOfProcessors > MAX_CORES)
        lpSystemInfo->dwNumberOfProcessors = MAX_CORES;
    lpSystemInfo->dwActiveProcessorMask &= CORE_MASK;
    if (lpSystemInfo->dwActiveProcessorMask == 0)
        lpSystemInfo->dwActiveProcessorMask = 1;
}

static VOID WINAPI HookedGetSystemInfo(LPSYSTEM_INFO lpSystemInfo) {
    if (g_origGetSystemInfo) {
        g_origGetSystemInfo(lpSystemInfo);
        ClampSystemInfo(lpSystemInfo);
    }
}

static VOID WINAPI HookedGetNativeSystemInfo(LPSYSTEM_INFO lpSystemInfo) {
    if (g_origGetNativeSystemInfo) {
        g_origGetNativeSystemInfo(lpSystemInfo);
        ClampSystemInfo(lpSystemInfo);
    }
}

static BOOL WINAPI HookedGetProcessAffinityMask(HANDLE hProcess, PDWORD_PTR lpProcMask, PDWORD_PTR lpSysMask) {
    BOOL ok = FALSE;
    if (g_origGetProcessAffinityMask) {
        ok = g_origGetProcessAffinityMask(hProcess, lpProcMask, lpSysMask);
        if (ok) {
            if (lpProcMask) {
                *lpProcMask &= CORE_MASK;
                if (*lpProcMask == 0) *lpProcMask = 1;
            }
            if (lpSysMask) {
                *lpSysMask &= CORE_MASK;
                if (*lpSysMask == 0) *lpSysMask = 1;
            }
        }
    }
    return ok;
}

static BOOL InstallHotpatchHook(void *pTarget, void *pDetour, void **ppOriginal) {
    BYTE *fn = (BYTE *)pTarget;
    BYTE *patchAddr;
    DWORD oldProt;
    INT32 rel;
    int i;
    BOOL isNop = TRUE, isInt3 = TRUE;

    if (!fn || !pDetour || !ppOriginal || !IsReadable(fn, 6)) return FALSE;
    if (fn[0] == 0xFF && fn[1] == 0x25) {
        BYTE **slot = *(BYTE ***)(fn + 2);
        if (IsReadable(slot, sizeof(void *)) && *slot) fn = *slot;
    }
    if (!IsReadable(fn - 5, 7) || fn[0] != 0x8B || fn[1] != 0xFF) return FALSE;

    patchAddr = fn - 5;
    for (i = 0; i < 5; i++) {
        if (patchAddr[i] != 0x90) isNop = FALSE;
        if (patchAddr[i] != 0xCC) isInt3 = FALSE;
    }
    if (!isNop && !isInt3) return FALSE;

    if (!VirtualProtect(patchAddr, 7, PAGE_EXECUTE_READWRITE, &oldProt)) return FALSE;
    *ppOriginal = (void *)(fn + 2);
    rel = (INT32)((BYTE *)pDetour - (patchAddr + 5));
    patchAddr[0] = 0xE9;
    *(INT32 *)(patchAddr + 1) = rel;
    fn[0] = 0xEB;
    fn[1] = 0xF9;
    FlushInstructionCache(GetCurrentProcess(), patchAddr, 7);
    VirtualProtect(patchAddr, 7, oldProt, &oldProt);
    return TRUE;
}

static BOOL PatchIAT(HMODULE hModule, const char *pszImportModule, const char *pszImportFunc, void *pNewFunc) {
    PIMAGE_DOS_HEADER pDos;
    PIMAGE_NT_HEADERS pNt;
    DWORD importRva;
    PIMAGE_IMPORT_DESCRIPTOR pDesc;

    if (!hModule) return FALSE;
    pDos = (PIMAGE_DOS_HEADER)hModule;
    if (pDos->e_magic != IMAGE_DOS_SIGNATURE) return FALSE;
    pNt = (PIMAGE_NT_HEADERS)((BYTE *)hModule + pDos->e_lfanew);
    if (pNt->Signature != IMAGE_NT_SIGNATURE) return FALSE;

    importRva = pNt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (importRva == 0) return FALSE;

    pDesc = (PIMAGE_IMPORT_DESCRIPTOR)((BYTE *)hModule + importRva);
    for (; pDesc->Name; pDesc++) {
        const char *modName = (const char *)((BYTE *)hModule + pDesc->Name);
        PIMAGE_THUNK_DATA pThunk, pOrig;
        if (_stricmp(modName, pszImportModule) != 0) continue;

        pThunk = (PIMAGE_THUNK_DATA)((BYTE *)hModule + pDesc->FirstThunk);
        pOrig = pDesc->OriginalFirstThunk
            ? (PIMAGE_THUNK_DATA)((BYTE *)hModule + pDesc->OriginalFirstThunk)
            : pThunk;

        for (; pOrig->u1.AddressOfData; pOrig++, pThunk++) {
            PIMAGE_IMPORT_BY_NAME pByName;
            DWORD oldProt;
            if (pOrig->u1.Ordinal & IMAGE_ORDINAL_FLAG) continue;
            pByName = (PIMAGE_IMPORT_BY_NAME)((BYTE *)hModule + pOrig->u1.AddressOfData);
            if (strcmp((const char *)pByName->Name, pszImportFunc) == 0) {
                if (VirtualProtect(&pThunk->u1.Function, sizeof(void *), PAGE_READWRITE, &oldProt)) {
                    pThunk->u1.Function = (ULONG_PTR)pNewFunc;
                    VirtualProtect(&pThunk->u1.Function, sizeof(void *), oldProt, &oldProt);
                    return TRUE;
                }
            }
        }
    }
    return FALSE;
}

static void HookApi(HMODULE hMain, HMODULE hKB, HMODULE hK32, const char *name, void *detour, void **origOut) {
    void *target = hKB ? (void *)GetProcAddress(hKB, name) : NULL;
    if (!target && hK32) target = (void *)GetProcAddress(hK32, name);
    if (target) {
        *origOut = target;
        InstallHotpatchHook(target, detour, origOut);
    }
    PatchIAT(hMain, "KERNEL32.dll", name, detour);
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpReserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        HMODULE hMain, hKB, hK32;
        DisableThreadLibraryCalls(hModule);
        SetEnvironmentVariableA("DISABLE_VK_LAYER_VALVE_steam_overlay_1", "1");
        SetEnvironmentVariableA("DISABLE_VK_LAYER_VALVE_steam_fossilize_1", "1");

        LoadRealDInput8();
        SetProcessAffinityMask(GetCurrentProcess(), CORE_MASK);

        hMain = GetModuleHandleA(NULL);
        hKB = GetModuleHandleA("kernelbase.dll");
        hK32 = GetModuleHandleA("kernel32.dll");

        HookApi(hMain, hKB, hK32, "GetSystemInfo", HookedGetSystemInfo, (void **)&g_origGetSystemInfo);
        HookApi(hMain, hKB, hK32, "GetNativeSystemInfo", HookedGetNativeSystemInfo, (void **)&g_origGetNativeSystemInfo);
        HookApi(hMain, hKB, hK32, "GetProcessAffinityMask", HookedGetProcessAffinityMask, (void **)&g_origGetProcessAffinityMask);
    }
    return TRUE;
}
