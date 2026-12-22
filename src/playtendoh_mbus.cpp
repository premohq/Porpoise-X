/* Porpoise - what the title links that Playtendoh's app doesn't, for the core file (playtendoh_core.h).
 * Copyright (C) 2026 Ruben (Project Porpoise)
 * SPDX-License-Identifier: GPL-3.0-or-later */
#ifdef PORPOISE_CORE
#include <cstddef>
#include <cstdint>
#include <mutex>

#include "trace.hpp"

extern "C"
{
    int sceSysmoduleLoadModuleInternal(std::uint32_t id);
    int sceKernelLoadStartModule(const char *path, std::size_t args, const void *argp, std::uint32_t flags, void *opt,
                                 int *result);
    int sceKernelDlsym(int handle, const char *name, void **address);
}

/* The device bus, for a PlayStation Move (porpoise_move.cpp). The program links libSceMbus; the app doesn't
 * start with it, for one emulator's one accessory, so it's loaded when the Move is first looked for. Where it
 * can't be, there is no Move, as where the console has none. */
namespace
{
void *mbus(const char *name)
{
    static std::mutex lock;
    static int module = 0;
    std::lock_guard<std::mutex> held(lock);
    if (module == 0)
    {
        (void)sceSysmoduleLoadModuleInternal(0x8000001e);
        int result = 0;
        module = sceKernelLoadStartModule("/system/common/lib/libSceMbus.sprx", 0, nullptr, 0, nullptr, &result);
        ps5::debug::mark_value("move: the device bus's module", module);
        if (module == 0)
            module = -1;
    }
    void *address = nullptr;
    return module > 0 && sceKernelDlsym(module, name, &address) == 0 ? address : nullptr;
}
} // namespace

extern "C" int sceMbusInit(void)
{
    static const auto call = reinterpret_cast<int (*)()>(mbus("sceMbusInit"));
    return call ? call() : -1;
}
extern "C" int sceMbusResolveByUserId(int type, int user, int index)
{
    static const auto call = reinterpret_cast<int (*)(int, int, int)>(mbus("sceMbusResolveByUserId"));
    return call ? call(type, user, index) : -1;
}
extern "C" int sceMbusAddHandle(int type, int user, int handle)
{
    static const auto call = reinterpret_cast<int (*)(int, int, int)>(mbus("sceMbusAddHandle"));
    return call ? call(type, user, handle) : -1;
}
extern "C" int sceMbusRemoveHandle(int type, int handle)
{
    static const auto call = reinterpret_cast<int (*)(int, int)>(mbus("sceMbusRemoveHandle"));
    return call ? call(type, handle) : -1;
}
#endif
