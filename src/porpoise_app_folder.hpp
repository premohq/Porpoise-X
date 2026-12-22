/* Porpoise - the app's folder in Playtendoh's core file (playtendoh_core.h).
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The program is always /app0, but Playtendoh's own process may have none: once the HEN has freed it, it
 * sees the console's root, and finds its folder there. It says where in the environment before it loads the
 * file, as some of these paths are read while it loads. */
#pragma once

#include <cstdlib>
#include <map>
#include <mutex>
#include <string>

namespace porpoise
{
struct AppFolder
{
};

/* PORPOISE_APP "/content" as a string that stays, like the literal it is in the program. */
inline const char *operator%(AppFolder, const char *under)
{
    static std::mutex lock;
    static std::map<std::string, std::string> made;
    std::lock_guard<std::mutex> held(lock);
    std::string &path = made[under];
    if (path.empty())
    {
        const char *const folder = std::getenv("PORPOISE_APP_FOLDER");
        path = std::string(folder && *folder ? folder : "/app0/retro/porpoise") + under;
    }
    return path.c_str();
}
} // namespace porpoise
