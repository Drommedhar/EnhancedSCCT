#ifndef EE_GAMEUI_PROTOCOL_H
#define EE_GAMEUI_PROTOCOL_H

/* Game UI presenter protocol v1.0. The game (producer) owns load state and choices are applied by the game.
   Messages travel over the simulation transport v1 (ee_sim_shared rings and events) under the base name
   Local\EnhancedEngine.ui.NAME. Pixels travel in a separate mapping, Local\EnhancedEngine.ui.NAME.pixels.PID. */

#include <stddef.h>
#include <stdint.h>

#define EE_UI_MAGIC UINT32_C(0x49554545)
#define EE_UI_MAJOR 1
#define EE_UI_MINOR 0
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
    /* Presenter to game, on the controls ring. */
    EE_UI_ACK=64, EE_UI_SHOWN, EE_UI_CHOICE, EE_UI_VIDEO_CONTROL, EE_UI_HIDDEN, EE_UI_PRESENTER_HEARTBEAT
};
enum ee_ui_capability { EE_UI_CAP_LOADING=1, EE_UI_CAP_BRIEFING=2, EE_UI_CAP_VIDEO=4, EE_UI_CAP_LOADOUT=8 };
#define EE_UI_CAPABILITIES 15
enum ee_ui_result { EE_UI_ACCEPTED=0, EE_UI_VERSION_MISMATCH=1, EE_UI_CAPABILITY_MISMATCH=2, EE_UI_BUSY=3 };
enum ee_ui_window_flag { EE_UI_WINDOW_EXCLUSIVE=1 };
enum ee_ui_load_flag { EE_UI_LOAD_SOLO=1, EE_UI_LOAD_BRIEFING=2, EE_UI_LOAD_VIDEO=4, EE_UI_LOAD_LOADOUT=8 };
enum ee_ui_load_result { EE_UI_LOAD_OK=0, EE_UI_LOAD_FAILED=1 };
enum ee_ui_text_kind {
    EE_UI_TEXT_TITLE=1, EE_UI_TEXT_LOCATION, EE_UI_TEXT_OVERVIEW, EE_UI_TEXT_TIP, EE_UI_TEXT_PERSON_NAME,
    EE_UI_TEXT_PERSON_DETAIL, EE_UI_TEXT_LOADOUT_LABEL, EE_UI_TEXT_LOADOUT_DETAIL, EE_UI_TEXT_CAPTION
};
enum ee_ui_image_kind { EE_UI_IMAGE_MAP=1, EE_UI_IMAGE_PERSON=2 };
enum ee_ui_pixel_format { EE_UI_BGRA8=1, EE_UI_BGRX8=2 };
enum ee_ui_video_state { EE_UI_VIDEO_OPEN=1, EE_UI_VIDEO_ENDED=2, EE_UI_VIDEO_CLOSED=3, EE_UI_VIDEO_FAILED=4 };
enum ee_ui_video_command { EE_UI_VIDEO_STOP=1, EE_UI_VIDEO_PAUSE=2, EE_UI_VIDEO_RESUME=3 };
enum ee_ui_choice_flag { EE_UI_CHOICE_CONFIRMED=1, EE_UI_CHOICE_VIDEO_SEEN=2, EE_UI_CHOICE_BRIEFING_SEEN=4 };
enum ee_ui_abort_reason { EE_UI_ABORT_FALLBACK=1, EE_UI_ABORT_LOAD_FAILED=2, EE_UI_ABORT_EXCLUSIVE=3, EE_UI_ABORT_SHUTDOWN=4 };
enum ee_ui_hidden_reason { EE_UI_HIDDEN_HANDOVER=1, EE_UI_HIDDEN_ABORT=2, EE_UI_HIDDEN_WINDOW_LOST=3 };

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
EE_UI_ASSERT(pixels, sizeof(ee_ui_pixels)==64);
EE_UI_ASSERT(slot, sizeof(ee_ui_slot)==32);
#undef EE_UI_ASSERT

#endif
