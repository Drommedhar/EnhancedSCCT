#ifndef EE_GAMEUI_PROTOCOL_H
#define EE_GAMEUI_PROTOCOL_H

/* Game UI presenter protocol v1.2. The game (producer) owns load, menu and HUD state; every choice is applied by
   the game through its own logic. Messages travel over the simulation transport v1 (ee_sim_shared rings and events)
   under the base name Local\EnhancedEngine.ui.NAME. Pixels travel in a separate mapping,
   Local\EnhancedEngine.ui.NAME.pixels.PID. Minor 1 only adds messages and capability bits: a 1.0 peer ignores
   the new types and the other side uses only the capabilities both sides acknowledged. */

#include <stddef.h>
#include <stdint.h>

#define EE_UI_MAGIC UINT32_C(0x49554545)
#define EE_UI_MAJOR 1
#define EE_UI_MINOR 2
#define EE_UI_MESSAGE_BYTES 512
#define EE_UI_HEARTBEAT_MS 250
#define EE_UI_TIMEOUT_MS 1500
#define EE_UI_TEXT_CHUNK 448
#define EE_UI_MAP_NAME 64
#define EE_UI_LOADOUTS 8
#define EE_UI_PIXELS_MAGIC UINT32_C(0x58504545)
#define EE_UI_PIXELS_VERSION 1
#define EE_UI_PIXELS_MAX_BYTES (UINT32_C(32) << 20)
enum ee_ui_type {
    /* Game to presenter, on the updates ring. */
    EE_UI_HELLO=1, EE_UI_HEARTBEAT, EE_UI_GOODBYE, EE_UI_WINDOW, EE_UI_LOAD_BEGIN, EE_UI_LOAD_PROGRESS,
    EE_UI_LOAD_END, EE_UI_TEXT, EE_UI_IMAGE, EE_UI_VIDEO, EE_UI_VIDEO_FRAME, EE_UI_LOADOUT, EE_UI_HANDOVER,
    EE_UI_ABORT,
    /* Minor 1, game to presenter. */
    EE_UI_SCENE, EE_UI_DISPLAY, EE_UI_LAYER, EE_UI_INPUT,
    /* Presenter to game, on the controls ring. */
    EE_UI_ACK=64, EE_UI_SHOWN, EE_UI_CHOICE, EE_UI_VIDEO_CONTROL, EE_UI_HIDDEN, EE_UI_PRESENTER_HEARTBEAT,
    /* Minor 1, presenter to game. */
    EE_UI_SCENE_SHOWN
};
enum ee_ui_capability {
    EE_UI_CAP_LOADING=1, EE_UI_CAP_BRIEFING=2, EE_UI_CAP_VIDEO=4, EE_UI_CAP_LOADOUT=8,
    EE_UI_CAP_MENU=16, EE_UI_CAP_HUD=32, EE_UI_CAP_INPUT=64, EE_UI_CAP_PRELOAD=128, EE_UI_CAP_GRAPHICS=256, EE_UI_CAP_SEMANTIC=512,
    /* The presenter draws into ee_ui_composite when the game is in exclusive fullscreen, loads included. */
    EE_UI_CAP_COMPOSITE=1024
};
/* The 1.0 set every peer must support, and everything this version knows. */
#define EE_UI_CAPABILITIES_REQUIRED 15
#define EE_UI_CAPABILITIES 2047
enum ee_ui_result { EE_UI_ACCEPTED=0, EE_UI_VERSION_MISMATCH=1, EE_UI_CAPABILITY_MISMATCH=2, EE_UI_BUSY=3 };
enum ee_ui_window_flag { EE_UI_WINDOW_EXCLUSIVE=1, EE_UI_WINDOW_BORDERLESS=2 };
/* PRELOAD: the load started before the game created its window (a map on the command line). The presenter shows
   its own window at the EE_UI_DISPLAY rectangle until a WINDOW message names the game window. */
enum ee_ui_load_flag { EE_UI_LOAD_SOLO=1, EE_UI_LOAD_BRIEFING=2, EE_UI_LOAD_VIDEO=4, EE_UI_LOAD_LOADOUT=8, EE_UI_LOAD_PRELOAD=16 };
enum ee_ui_load_result { EE_UI_LOAD_OK=0, EE_UI_LOAD_FAILED=1 };
enum ee_ui_text_kind {
    EE_UI_TEXT_TITLE=1, EE_UI_TEXT_LOCATION, EE_UI_TEXT_OVERVIEW, EE_UI_TEXT_TIP, EE_UI_TEXT_PERSON_NAME,
    EE_UI_TEXT_PERSON_DETAIL, EE_UI_TEXT_LOADOUT_LABEL, EE_UI_TEXT_LOADOUT_DETAIL, EE_UI_TEXT_CAPTION
};
enum ee_ui_image_kind { EE_UI_IMAGE_MAP=1, EE_UI_IMAGE_PERSON=2 };
enum ee_ui_pixel_format { EE_UI_BGRA8=1, EE_UI_BGRX8=2 };
enum ee_ui_video_state { EE_UI_VIDEO_OPEN=1, EE_UI_VIDEO_ENDED=2, EE_UI_VIDEO_CLOSED=3, EE_UI_VIDEO_FAILED=4 };
/* EE_UI_VIDEO_SPEAKER: the briefing shows speaker `video_id` (zero-based); the game plays that speaker's voice line.
   It never changes the movie's own command. */
enum ee_ui_video_command { EE_UI_VIDEO_STOP=1, EE_UI_VIDEO_PAUSE=2, EE_UI_VIDEO_RESUME=3, EE_UI_VIDEO_SPEAKER=4 };
enum ee_ui_choice_flag { EE_UI_CHOICE_CONFIRMED=1, EE_UI_CHOICE_VIDEO_SEEN=2, EE_UI_CHOICE_BRIEFING_SEEN=4 };
enum ee_ui_abort_reason { EE_UI_ABORT_FALLBACK=1, EE_UI_ABORT_LOAD_FAILED=2, EE_UI_ABORT_EXCLUSIVE=3, EE_UI_ABORT_SHUTDOWN=4 };
enum ee_ui_hidden_reason { EE_UI_HIDDEN_HANDOVER=1, EE_UI_HIDDEN_ABORT=2, EE_UI_HIDDEN_WINDOW_LOST=3 };

/* Minor 1. A scene says what the game shows outside a presented load: its menus (front end, pause, OPSAT) or the
   gameplay HUD. The presenter answers SCENE_SHOWN with the surface it actually shows (NONE when it cannot). */
enum ee_ui_surface { EE_UI_SURFACE_NONE=0, EE_UI_SURFACE_MENU=1, EE_UI_SURFACE_HUD=2, EE_UI_SURFACE_GRAPHICS=3 };
/* Matches the mod's display modes. */
enum ee_ui_display_mode { EE_UI_DISPLAY_FULLSCREEN=0, EE_UI_DISPLAY_BORDERLESS=1, EE_UI_DISPLAY_WINDOWED=2 };
/* Controller input the game read through its own pad layer, forwarded while the presenter has the foreground. */
enum ee_ui_input_button {
    EE_UI_INPUT_UP=1, EE_UI_INPUT_DOWN, EE_UI_INPUT_LEFT, EE_UI_INPUT_RIGHT, EE_UI_INPUT_ACCEPT, EE_UI_INPUT_BACK,
    EE_UI_INPUT_PREVIOUS, EE_UI_INPUT_NEXT, EE_UI_INPUT_START, EE_UI_INPUT_ALTERNATE, EE_UI_INPUT_SCROLL
};
enum ee_ui_input_state { EE_UI_INPUT_PRESS=1, EE_UI_INPUT_RELEASE, EE_UI_INPUT_REPEAT, EE_UI_INPUT_AXIS };
/* Exclusive fullscreen keeps the keyboard and mouse with the game during a presented load, so the game forwards them
   too: keys as the buttons above with EE_UI_INPUT_KEYBOARD set, number keys as CHOICE with x the zero-based number,
   the pointer as POINTER with x and y in [0,1] of the game's client area (AXIS moves, PRESS clicks), and the wheel as
   WHEEL with x in notches. */
enum ee_ui_input_forwarded { EE_UI_INPUT_POINTER=12, EE_UI_INPUT_CHOICE, EE_UI_INPUT_WHEEL, EE_UI_INPUT_KEYBOARD=0x100 };
#pragma pack(push,1)
typedef struct ee_ui_header {
    uint32_t magic;
    uint16_t major, minor;
    uint16_t type, reserved;
    uint32_t size;
    uint64_t sequence, time_us;
} ee_ui_header;
typedef struct ee_ui_hello {
    ee_ui_header header;
    uint64_t session_id;
    uint32_t capabilities, required_capabilities;
    uint16_t min_minor, max_minor;
    uint32_t game_pid;
    uint64_t game_window;
    uint32_t pixel_bytes, reserved;
} ee_ui_hello;
typedef struct ee_ui_ack {
    ee_ui_header header;
    uint64_t session_id;
    uint32_t capabilities, result;
    uint16_t major, minor;
    uint32_t presenter_pid;
    uint64_t presenter_window;
} ee_ui_ack;
typedef struct ee_ui_window {
    ee_ui_header header;
    uint64_t game_window;
    uint32_t flags, reserved;
} ee_ui_window;
typedef struct ee_ui_load_begin {
    ee_ui_header header;
    uint64_t load_id;
    uint32_t flags, reserved;
    char map[EE_UI_MAP_NAME];
} ee_ui_load_begin;
typedef struct ee_ui_load_progress {
    ee_ui_header header;
    uint64_t load_id;
    float progress;
    uint32_t step, steps, reserved;
} ee_ui_load_progress;
typedef struct ee_ui_load_end {
    ee_ui_header header;
    uint64_t load_id;
    uint32_t result, reserved;
} ee_ui_load_end;
typedef struct ee_ui_text {
    ee_ui_header header;
    uint64_t load_id;
    uint32_t kind, index, offset, total;
    uint16_t length, reserved;
    char utf8[EE_UI_TEXT_CHUNK];
} ee_ui_text;
typedef struct ee_ui_image {
    ee_ui_header header;
    uint64_t load_id;
    uint32_t kind, index, slot, sequence;
    uint32_t width, height, stride, format;
} ee_ui_image;
typedef struct ee_ui_video {
    ee_ui_header header;
    uint64_t load_id;
    uint32_t video_id, state;
    uint32_t width, height, frames, rate_num, rate_den, reserved;
} ee_ui_video;
typedef struct ee_ui_video_frame {
    ee_ui_header header;
    uint64_t load_id;
    uint32_t video_id, frame, slot, sequence;
} ee_ui_video_frame;
typedef struct ee_ui_loadout {
    ee_ui_header header;
    uint64_t load_id;
    uint32_t count, current;
    uint32_t types[EE_UI_LOADOUTS];
} ee_ui_loadout;
typedef struct ee_ui_handover {
    ee_ui_header header;
    uint64_t load_id;
    uint64_t game_qpc;
} ee_ui_handover;
typedef struct ee_ui_abort {
    ee_ui_header header;
    uint64_t load_id;
    uint32_t reason, reserved;
} ee_ui_abort;
typedef struct ee_ui_shown {
    ee_ui_header header;
    uint64_t load_id;
    uint64_t presenter_window;
} ee_ui_shown;
typedef struct ee_ui_choice {
    ee_ui_header header;
    uint64_t load_id;
    uint32_t loadout, flags;
} ee_ui_choice;
typedef struct ee_ui_video_control {
    ee_ui_header header;
    uint64_t load_id;
    uint32_t video_id, command;
} ee_ui_video_control;
typedef struct ee_ui_hidden {
    ee_ui_header header;
    uint64_t load_id;
    uint32_t reason, reserved;
} ee_ui_hidden;
/* Minor 1. */
typedef struct ee_ui_scene {
    ee_ui_header header;
    uint64_t serial;
    uint32_t surface, flags;
} ee_ui_scene;
typedef struct ee_ui_display {
    ee_ui_header header;
    uint32_t mode, width, height, reserved;
    int32_t monitor_left, monitor_top, monitor_right, monitor_bottom;
} ee_ui_display;
/* Minor 2. Live UI requires CAP_SEMANTIC. Lists, HUD and Graphics send inline state.
   A complex menu uses a sequence-guarded slot for menu::Page. UINT32_MAX means inline only.
   The game retains input and action authority. No drawn game controls cross this interface. */
typedef struct ee_ui_layer {
    ee_ui_header header;
    uint64_t serial;
    uint32_t slot, sequence, page;
    int16_t selection, cursor_x, cursor_y;
    uint16_t length;
    char labels[EE_UI_TEXT_CHUNK];
} ee_ui_layer;
typedef struct ee_ui_input {
    ee_ui_header header;
    uint32_t button, state;
    float x, y;
} ee_ui_input;
typedef struct ee_ui_scene_shown {
    ee_ui_header header;
    uint64_t serial;
    uint32_t surface, reserved;
} ee_ui_scene_shown;
#pragma pack(pop)

/* The pixels mapping: this header, then `slots` slots of `slot_bytes` bytes, each an ee_ui_slot followed by
   pixel rows. A writer stores begin=n, writes the slot, then stores end=n. A reader that sees end==n before
   copying and begin==n after copying has an untorn copy. Use full-barrier Interlocked operations on both words. */
#pragma pack(push,4)
typedef struct ee_ui_pixels {
    uint32_t magic, version, slot_bytes, slots;
    uint8_t reserved[48];
} ee_ui_pixels;
typedef struct ee_ui_slot {
    uint32_t begin, end;
    uint32_t width, height, stride, format;
    uint8_t reserved[8];
} ee_ui_slot;
#pragma pack(pop)

/* Exclusive fullscreen: no window can cover the game, so the presenter writes the frame it would show into the
   mapping Local\EnhancedEngine.ui.NAME.composite.PID (PID of the game) and the game blends it over its back buffer
   before Present. The game stores its back buffer size in want_width and want_height; the presenter draws at that
   size and writes an ee_ui_composite header followed by height rows of stride bytes of premultiplied BGRA. The
   presenter stores begin=n, writes the frame, then stores end=n, as for ee_ui_slot. width 0 means no frame. */
#define EE_UI_COMPOSITE_MAGIC 0x50434545u
#define EE_UI_COMPOSITE_MAX_PIXELS (7680u * 4320u)
/* ee_ui_composite.surface of a presented load's frame (loading screen and briefing). */
#define EE_UI_COMPOSITE_LOAD 0x100u
#pragma pack(push,4)
typedef struct ee_ui_composite {
    uint32_t magic, version;
    uint32_t begin, end;
    uint32_t width, height, stride;
    uint32_t want_width, want_height;
    uint32_t surface;
    uint64_t serial;
    uint8_t reserved[16];
} ee_ui_composite;
#pragma pack(pop)

#define EE_UI_ASSERT(name, expr) typedef char ee_ui_assert_##name[(expr) ? 1 : -1]
EE_UI_ASSERT(header, sizeof(ee_ui_header)==32 && offsetof(ee_ui_header,sequence)==16);
EE_UI_ASSERT(hello, sizeof(ee_ui_hello)==72);
EE_UI_ASSERT(ack, sizeof(ee_ui_ack)==64);
EE_UI_ASSERT(window, sizeof(ee_ui_window)==48);
EE_UI_ASSERT(begin, sizeof(ee_ui_load_begin)==112);
EE_UI_ASSERT(progress, sizeof(ee_ui_load_progress)==56);
EE_UI_ASSERT(end, sizeof(ee_ui_load_end)==48);
EE_UI_ASSERT(text, sizeof(ee_ui_text)==508 && sizeof(ee_ui_text)<=EE_UI_MESSAGE_BYTES);
EE_UI_ASSERT(image, sizeof(ee_ui_image)==72);
EE_UI_ASSERT(video, sizeof(ee_ui_video)==72);
EE_UI_ASSERT(frame, sizeof(ee_ui_video_frame)==56);
EE_UI_ASSERT(loadout, sizeof(ee_ui_loadout)==80);
EE_UI_ASSERT(handover, sizeof(ee_ui_handover)==48);
EE_UI_ASSERT(abort, sizeof(ee_ui_abort)==48);
EE_UI_ASSERT(shown, sizeof(ee_ui_shown)==48);
EE_UI_ASSERT(choice, sizeof(ee_ui_choice)==48);
EE_UI_ASSERT(control, sizeof(ee_ui_video_control)==48);
EE_UI_ASSERT(hidden, sizeof(ee_ui_hidden)==48);
EE_UI_ASSERT(scene, sizeof(ee_ui_scene)==48);
EE_UI_ASSERT(display, sizeof(ee_ui_display)==64);
EE_UI_ASSERT(layer, sizeof(ee_ui_layer)==508);
EE_UI_ASSERT(input, sizeof(ee_ui_input)==48);
EE_UI_ASSERT(scene_shown, sizeof(ee_ui_scene_shown)==48);
EE_UI_ASSERT(pixels, sizeof(ee_ui_pixels)==64);
EE_UI_ASSERT(slot, sizeof(ee_ui_slot)==32);
EE_UI_ASSERT(composite, sizeof(ee_ui_composite)==64 && offsetof(ee_ui_composite,serial)==40);
#undef EE_UI_ASSERT

#endif
