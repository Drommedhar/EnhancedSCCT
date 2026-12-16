#pragma once
#include <mutex>

// binkw32 keeps global state (the sound track table, the mixer) that its opens, frames and closes all touch. The
// loading video's decode thread, the presenter's briefing video thread and the game's own movies run at the same time
// across a map load, so every Bink call made by the mod's threads holds this lock.
inline std::recursive_mutex& BinkApiLock()
{
    static std::recursive_mutex lock;
    return lock;
}
