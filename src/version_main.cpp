// version.dll proxy + Mono internal mod for PC Building Simulator (Unity 2018.4.16f1)
// Build: run build.bat (MSVC x64 /std:c++20)

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <utility>
#include <atomic>

struct MonoDomain;
struct MonoAssembly;
struct MonoImage;
struct MonoClass;
struct MonoMethod;
struct MonoObject;
struct MonoThread;
struct MonoType;
struct MonoArray {
    void* obj[2];
    void* bounds;
    uintptr_t max_length;
    void* vector[1];
};

namespace mono {
    using fn_get_root_domain      = MonoDomain* (*)();
    using fn_thread_attach        = MonoThread* (*)(MonoDomain*);
    using fn_thread_detach        = void (*)(MonoThread*);
    using fn_domain_assembly_open = MonoAssembly* (*)(MonoDomain*, const char*);
    using fn_assembly_get_image   = MonoImage* (*)(MonoAssembly*);
    using fn_class_from_name      = MonoClass* (*)(MonoImage*, const char*, const char*);
    using fn_class_get_type       = MonoType* (*)(MonoClass*);
    using fn_type_get_object      = MonoObject* (*)(MonoDomain*, MonoType*);
    using fn_class_get_method     = MonoMethod* (*)(MonoClass*, const char*, int);
    using fn_compile_method       = void* (*)(MonoMethod*);
    using fn_runtime_invoke       = MonoObject* (*)(MonoMethod*, void*, void**, MonoObject**);
    using fn_object_unbox         = void* (*)(MonoObject*);

    inline fn_get_root_domain      get_root_domain = nullptr;
    inline fn_thread_attach        thread_attach = nullptr;
    inline fn_thread_detach        thread_detach = nullptr;
    inline fn_domain_assembly_open domain_assembly_open = nullptr;
    inline fn_assembly_get_image   assembly_get_image = nullptr;
    inline fn_class_from_name      class_from_name = nullptr;
    inline fn_class_get_type       class_get_type = nullptr;
    inline fn_type_get_object      type_get_object = nullptr;
    inline fn_class_get_method     class_get_method = nullptr;
    inline fn_compile_method       compile_method = nullptr;
    inline fn_runtime_invoke       runtime_invoke = nullptr;
    inline fn_object_unbox         object_unbox = nullptr;

    template <typename T>
    bool resolve(HMODULE m, const char* name, T& out) {
        out = reinterpret_cast<T>(GetProcAddress(m, name));
        return out != nullptr;
    }

    bool init(HMODULE m) {
        return resolve(m, "mono_get_root_domain", get_root_domain)
            && resolve(m, "mono_thread_attach", thread_attach)
            && resolve(m, "mono_thread_detach", thread_detach)
            && resolve(m, "mono_domain_assembly_open", domain_assembly_open)
            && resolve(m, "mono_assembly_get_image", assembly_get_image)
            && resolve(m, "mono_class_from_name", class_from_name)
            && resolve(m, "mono_class_get_type", class_get_type)
            && resolve(m, "mono_type_get_object", type_get_object)
            && resolve(m, "mono_class_get_method_from_name", class_get_method)
            && resolve(m, "mono_compile_method", compile_method)
            && resolve(m, "mono_runtime_invoke", runtime_invoke)
            && resolve(m, "mono_object_unbox", object_unbox);
    }
}

struct BytePatch {
    uint8_t* addr = nullptr;
    uint8_t orig[3]{};
    bool active = false;

    bool apply(uint8_t* target) {
        if (!target || active) return false;
        DWORD old_prot = 0;
        if (!VirtualProtect(target, 3, PAGE_EXECUTE_READWRITE, &old_prot)) return false;
        std::memcpy(orig, target, 3);
        target[0] = 0xB0; // mov al, 1
        target[1] = 0x01;
        target[2] = 0xC3; // ret
        VirtualProtect(target, 3, old_prot, &old_prot);
        FlushInstructionCache(GetCurrentProcess(), target, 3);
        addr = target;
        active = true;
        return true;
    }

    void restore() {
        if (!active || !addr) return;
        DWORD old_prot = 0;
        if (VirtualProtect(addr, 3, PAGE_EXECUTE_READWRITE, &old_prot)) {
            std::memcpy(addr, orig, 3);
            VirtualProtect(addr, 3, old_prot, &old_prot);
            FlushInstructionCache(GetCurrentProcess(), addr, 3);
        }
        active = false;
    }
};

static std::atomic<bool> g_running{true};
static BytePatch g_dlc_patch;

static MonoObject* get_career_status(MonoImage* firstpass) {
    MonoClass* cls = mono::class_from_name(firstpass, "", "CareerStatus");
    if (!cls) return nullptr;
    MonoMethod* m_get = mono::class_get_method(cls, "Get", 0);
    if (!m_get) return nullptr;
    MonoObject* exc = nullptr;
    return mono::runtime_invoke(m_get, nullptr, nullptr, &exc);
}

static void print_career_stats(MonoImage* firstpass) {
    MonoObject* cs = get_career_status(firstpass);
    if (!cs) {
        std::printf("[!] CareerStatus.Get() returned null (enter Career mode first).\n");
        return;
    }
    MonoClass* cls = mono::class_from_name(firstpass, "", "CareerStatus");
    MonoMethod* m_cash  = mono::class_get_method(cls, "GetCash", 0);
    MonoMethod* m_kudos = mono::class_get_method(cls, "GetKudos", 0);
    MonoObject* exc = nullptr;
    int32_t cash = 0, kudos = 0;
    if (m_cash) {
        MonoObject* r = mono::runtime_invoke(m_cash, cs, nullptr, &exc);
        if (r) cash = *reinterpret_cast<int32_t*>(mono::object_unbox(r));
    }
    if (m_kudos) {
        MonoObject* r = mono::runtime_invoke(m_kudos, cs, nullptr, &exc);
        if (r) kudos = *reinterpret_cast<int32_t*>(mono::object_unbox(r));
    }
    std::printf("[CareerStatus] Cash=$%d | Kudos(XP)=%d\n", cash, kudos);
}

static void add_career_value(MonoImage* firstpass, const char* method_name, int32_t amount) {
    MonoObject* cs = get_career_status(firstpass);
    if (!cs) {
        std::printf("[!] CareerStatus.Get() is null.\n");
        return;
    }
    MonoClass* cls = mono::class_from_name(firstpass, "", "CareerStatus");
    MonoMethod* fn = mono::class_get_method(cls, method_name, 1);
    if (!fn) return;
    void* args[1] = { &amount };
    MonoObject* exc = nullptr;
    mono::runtime_invoke(fn, cs, args, &exc);
    std::printf("[+] CareerStatus::%s(%d)\n", method_name, amount);
}

static void toggle_debug_menus(MonoDomain* dom, MonoImage* firstpass, MonoImage* ucore) {
    MonoClass* res_cls  = mono::class_from_name(ucore, "UnityEngine", "Resources");
    MonoClass* comp_cls = mono::class_from_name(ucore, "UnityEngine", "Component");
    MonoClass* go_cls   = mono::class_from_name(ucore, "UnityEngine", "GameObject");
    if (!res_cls || !comp_cls || !go_cls) return;

    MonoMethod* m_find   = mono::class_get_method(res_cls, "FindObjectsOfTypeAll", 1);
    MonoMethod* m_get_go = mono::class_get_method(comp_cls, "get_gameObject", 0);
    MonoMethod* m_active = mono::class_get_method(go_cls, "get_activeSelf", 0);
    MonoMethod* m_setact = mono::class_get_method(go_cls, "SetActive", 1);
    if (!m_find || !m_get_go || !m_active || !m_setact) return;

    const char* targets[][2] = {
        { "FuturLab", "FuturLabDebugMenu" },
        { "",         "DebugMenu" },
        { "FuturLab", "DebugDLCMiscMenu" }
    };

    for (auto& t : targets) {
        MonoClass* cls = mono::class_from_name(firstpass, t[0], t[1]);
        if (!cls) continue;
        MonoObject* type_obj = mono::type_get_object(dom, mono::class_get_type(cls));
        void* fargs[1] = { type_obj };
        MonoObject* exc = nullptr;
        auto* arr = reinterpret_cast<MonoArray*>(mono::runtime_invoke(m_find, nullptr, fargs, &exc));
        if (!arr || arr->max_length == 0) {
            std::printf("[DebugMenu] %s.%s: 0 instances loaded.\n", t[0], t[1]);
            continue;
        }
        for (uintptr_t i = 0; i < arr->max_length; ++i) {
            auto* comp = reinterpret_cast<MonoObject*>(arr->vector[i]);
            if (!comp) continue;
            MonoObject* go = mono::runtime_invoke(m_get_go, comp, nullptr, &exc);
            if (!go) continue;
            MonoObject* act_obj = mono::runtime_invoke(m_active, go, nullptr, &exc);
            bool next = !(act_obj ? *reinterpret_cast<bool*>(mono::object_unbox(act_obj)) : false);
            void* sargs[1] = { &next };
            mono::runtime_invoke(m_setact, go, sargs, &exc);
            std::printf("[DebugMenu] %s.%s[%llu] -> %s\n",
                        t[0], t[1], static_cast<unsigned long long>(i), next ? "ACTIVE" : "INACTIVE");
        }
    }
}

static void toggle_dlc_unlock(MonoImage* firstpass) {
    if (g_dlc_patch.active) {
        g_dlc_patch.restore();
        std::printf("[DLC] Restored original PartsDLCManager::IsDLCInstalled\n");
        return;
    }
    MonoClass* cls = mono::class_from_name(firstpass, "PCBS", "PartsDLCManager");
    if (!cls) return;
    MonoMethod* m = mono::class_get_method(cls, "IsDLCInstalled", 1);
    if (!m) return;
    auto* native_fn = reinterpret_cast<uint8_t*>(mono::compile_method(m));
    if (g_dlc_patch.apply(native_fn)) {
        std::printf("[DLC] Patched IsDLCInstalled @ %p (returns true)\n", native_fn);
    } else {
        std::printf("[-] Failed to patch IsDLCInstalled\n");
    }
}

static DWORD WINAPI worker_thread(LPVOID) {
    AllocConsole();
    FILE* fp = nullptr;
    freopen_s(&fp, "CONOUT$", "w", stdout);
    std::printf("[+] PCBS version.dll proxy loaded. Waiting for mono.dll...\n");

    HMODULE hmono = nullptr;
    while (g_running && !(hmono = GetModuleHandleW(L"mono.dll"))) {
        Sleep(100);
    }
    if (!hmono || !mono::init(hmono)) {
        std::printf("[-] Failed to resolve mono.dll exports.\n");
        return 1;
    }

    MonoDomain* dom = nullptr;
    while (g_running && !(dom = mono::get_root_domain())) {
        Sleep(100);
    }
    if (!dom) return 1;

    MonoThread* thr = mono::thread_attach(dom);
    MonoImage* img_fp = nullptr;
    MonoImage* img_uc = nullptr;
    while (g_running && (!img_fp || !img_uc)) {
        if (!img_fp) {
            if (auto* a = mono::domain_assembly_open(dom, "PCBS_Data/Managed/Assembly-CSharp-firstpass.dll"))
                img_fp = mono::assembly_get_image(a);
        }
        if (!img_uc) {
            if (auto* a = mono::domain_assembly_open(dom, "PCBS_Data/Managed/UnityEngine.CoreModule.dll"))
                img_uc = mono::assembly_get_image(a);
        }
        Sleep(200);
    }
    if (!g_running) {
        if (thr) mono::thread_detach(thr);
        return 0;
    }

    std::printf("[+] Attached to Mono. Hotkeys:\n");
    std::printf("    F1  = Print Career Cash & Kudos(XP)\n");
    std::printf("    F2  = Add +$10,000 Cash\n");
    std::printf("    F3  = Add +1,000 Kudos (XP)\n");
    std::printf("    F4  = Toggle FuturLabDebugMenu / DebugMenu / DebugDLCMiscMenu\n");
    std::printf("    F5  = Toggle In-Memory DLC Unlock (PartsDLCManager::IsDLCInstalled)\n");
    std::printf("    END = Restore patches & hide console\n");

    while (g_running) {
        if (GetAsyncKeyState(VK_F1) & 1) print_career_stats(img_fp);
        if (GetAsyncKeyState(VK_F2) & 1) add_career_value(img_fp, "AddCash", 10000);
        if (GetAsyncKeyState(VK_F3) & 1) add_career_value(img_fp, "AddKudos", 1000);
        if (GetAsyncKeyState(VK_F4) & 1) toggle_debug_menus(dom, img_fp, img_uc);
        if (GetAsyncKeyState(VK_F5) & 1) toggle_dlc_unlock(img_fp);
        if (GetAsyncKeyState(VK_END) & 1) { g_running = false; break; }
        Sleep(100);
    }

    g_dlc_patch.restore();
    if (thr) mono::thread_detach(thr);
    if (fp) std::fclose(fp);
    FreeConsole();
    return 0;
}

static HMODULE g_real_version = nullptr;

static void init_real_version() {
    if (g_real_version) return;
    wchar_t sys_dir[MAX_PATH]{};
    GetSystemDirectoryW(sys_dir, MAX_PATH);
    wchar_t path[MAX_PATH]{};
    std::swprintf(path, MAX_PATH, L"%s\\version.dll", sys_dir);
    g_real_version = LoadLibraryW(path);
}

template <typename Fn, typename... Args>
static auto call_real(const char* name, Args... args) -> decltype(std::declval<Fn>()(args...)) {
    init_real_version();
    auto fn = g_real_version ? reinterpret_cast<Fn>(GetProcAddress(g_real_version, name)) : nullptr;
    if (!fn) {
        using Ret = decltype(std::declval<Fn>()(args...));
        return Ret{};
    }
    return fn(args...);
}

extern "C" {
    BOOL WINAPI GetFileVersionInfoA(LPCSTR a, DWORD b, DWORD c, LPVOID d) {
        return call_real<decltype(&GetFileVersionInfoA)>("GetFileVersionInfoA", a, b, c, d);
    }
    BOOL WINAPI GetFileVersionInfoW(LPCWSTR a, DWORD b, DWORD c, LPVOID d) {
        return call_real<decltype(&GetFileVersionInfoW)>("GetFileVersionInfoW", a, b, c, d);
    }
    DWORD WINAPI GetFileVersionInfoSizeA(LPCSTR a, LPDWORD b) {
        return call_real<decltype(&GetFileVersionInfoSizeA)>("GetFileVersionInfoSizeA", a, b);
    }
    DWORD WINAPI GetFileVersionInfoSizeW(LPCWSTR a, LPDWORD b) {
        return call_real<decltype(&GetFileVersionInfoSizeW)>("GetFileVersionInfoSizeW", a, b);
    }
    BOOL WINAPI GetFileVersionInfoExA(DWORD a, LPCSTR b, DWORD c, DWORD d, LPVOID e) {
        return call_real<decltype(&GetFileVersionInfoExA)>("GetFileVersionInfoExA", a, b, c, d, e);
    }
    BOOL WINAPI GetFileVersionInfoExW(DWORD a, LPCWSTR b, DWORD c, DWORD d, LPVOID e) {
        return call_real<decltype(&GetFileVersionInfoExW)>("GetFileVersionInfoExW", a, b, c, d, e);
    }
    DWORD WINAPI GetFileVersionInfoSizeExA(DWORD a, LPCSTR b, LPDWORD c) {
        return call_real<decltype(&GetFileVersionInfoSizeExA)>("GetFileVersionInfoSizeExA", a, b, c);
    }
    DWORD WINAPI GetFileVersionInfoSizeExW(DWORD a, LPCWSTR b, LPDWORD c) {
        return call_real<decltype(&GetFileVersionInfoSizeExW)>("GetFileVersionInfoSizeExW", a, b, c);
    }
    int WINAPI GetFileVersionInfoByHandle(int a, LPCWSTR b, int c, int d) {
        using fn_t = int (WINAPI*)(int, LPCWSTR, int, int);
        return call_real<fn_t>("GetFileVersionInfoByHandle", a, b, c, d);
    }
    DWORD WINAPI VerFindFileA(DWORD a, LPCSTR b, LPCSTR c, LPCSTR d, LPSTR e, PUINT f, LPSTR g, PUINT h) {
        return call_real<decltype(&VerFindFileA)>("VerFindFileA", a, b, c, d, e, f, g, h);
    }
    DWORD WINAPI VerFindFileW(DWORD a, LPCWSTR b, LPCWSTR c, LPCWSTR d, LPWSTR e, PUINT f, LPWSTR g, PUINT h) {
        return call_real<decltype(&VerFindFileW)>("VerFindFileW", a, b, c, d, e, f, g, h);
    }
    DWORD WINAPI VerInstallFileA(DWORD a, LPCSTR b, LPCSTR c, LPCSTR d, LPCSTR e, LPCSTR f, LPSTR g, PUINT h) {
        return call_real<decltype(&VerInstallFileA)>("VerInstallFileA", a, b, c, d, e, f, g, h);
    }
    DWORD WINAPI VerInstallFileW(DWORD a, LPCWSTR b, LPCWSTR c, LPCWSTR d, LPCWSTR e, LPCWSTR f, LPWSTR g, PUINT h) {
        return call_real<decltype(&VerInstallFileW)>("VerInstallFileW", a, b, c, d, e, f, g, h);
    }
    DWORD WINAPI VerLanguageNameA(DWORD a, LPSTR b, DWORD c) {
        return call_real<decltype(&VerLanguageNameA)>("VerLanguageNameA", a, b, c);
    }
    DWORD WINAPI VerLanguageNameW(DWORD a, LPWSTR b, DWORD c) {
        return call_real<decltype(&VerLanguageNameW)>("VerLanguageNameW", a, b, c);
    }
    BOOL WINAPI VerQueryValueA(LPCVOID a, LPCSTR b, LPVOID* c, PUINT d) {
        return call_real<decltype(&VerQueryValueA)>("VerQueryValueA", a, b, c, d);
    }
    BOOL WINAPI VerQueryValueW(LPCVOID a, LPCWSTR b, LPVOID* c, PUINT d) {
        return call_real<decltype(&VerQueryValueW)>("VerQueryValueW", a, b, c, d);
    }
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        HANDLE h = CreateThread(nullptr, 0, worker_thread, nullptr, 0, nullptr);
        if (h) CloseHandle(h);
    } else if (reason == DLL_PROCESS_DETACH) {
        g_running = false;
        g_dlc_patch.restore();
    }
    return TRUE;
}
