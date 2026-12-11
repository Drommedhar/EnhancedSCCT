#pragma once

#define APP_NAME        "EnhancedSCCT"
#define APP_COMPANY     "Joshhhuaaa"
#define APP_COPYRIGHT   "Copyright (c) 2026 Joshhhuaaa"
#define APP_DESCRIPTION "Enhanced SCCT"
#define APP_FILENAME    APP_NAME ".asi"

#define VERSION_MAJOR    1
#define VERSION_MINOR    1
#define VERSION_REVISION ""

// Host and client versions must match to see and join each other's games. Retail 1.05 used 105, so
// anything from 200 up is for Enhanced; 0 leaves the game's own number alone.
// Bump only when a build is no longer co-op compatible with the previous one.
#define NET_VERSION      201

#define STRINGIFY_(x)   #x
#define STRINGIFY(x)    STRINGIFY_(x)
#define APP_STRING  STRINGIFY(VERSION_MAJOR) "." STRINGIFY(VERSION_MINOR) VERSION_REVISION
#define VERSION_NUMBER  VERSION_MAJOR, VERSION_MINOR, 0, 0
