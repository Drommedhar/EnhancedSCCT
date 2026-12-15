#ifndef EE_SCCTEDIT_PROTOCOL_H
#define EE_SCCTEDIT_PROTOCOL_H

/* The live link between the engine editor (x64) and SCCTEd, the game's own editor, running hidden inside the game's
 * 32-bit process through the mod (docs/scctedit.md). It reuses the Phase 5 transport of ee_sim_protocol.h: the same
 * 32-byte header layout, the same shared mapping with two single-producer/single-consumer rings of 512-byte slots, and
 * the same ready/identity handshake. Only the magic, the mapping names and the message types differ.
 *
 * - The backend (the mod's plugin inside SCCTEd) creates Local\EnhancedEngine.scctedit.NAME.map, .updates and
 *   .controls. NAME comes from the editor through the game's command line (-eelink=NAME).
 * - "updates" carries backend -> editor messages, "controls" editor -> backend messages.
 * - Positions are game units (left-handed, Z up), rotations UE2 rotator units (65536 per turn), as T3D writes them.
 * - Actors are identified by actor_id, the 64-bit FNV-1a hash of the lower-case actor name, and carry the name too.
 * - Text fields are NUL-terminated UTF-8 and zero padded.
 */

#include "ee_sim_protocol.h"

#define EE_SCED_MAGIC UINT32_C(0x44454353) /* "SCED" */
#define EE_SCED_MAJOR 1
#define EE_SCED_MINOR 1
#define EE_SCED_NAME_BYTES 64
#define EE_SCED_PATH_BYTES 160
#define EE_SCED_TEXT_BYTES 400
#define EE_SCED_SELECTION_IDS 56
/* The backend's exit code when it must be started once more: the first start extracted dynamic-pc.umd. */
#define EE_SCED_EXIT_RESTART 0x5CED

enum ee_sced_type {
    /* backend -> editor */
    EE_SCED_HELLO=1, EE_SCED_MAP, EE_SCED_ACTOR, EE_SCED_ACTOR_REMOVED, EE_SCED_SNAPSHOT_END,
    EE_SCED_SELECTION, EE_SCED_CAMERA, EE_SCED_WINDOW, EE_SCED_RESULT, EE_SCED_DIALOG,
    EE_SCED_HEARTBEAT, EE_SCED_GOODBYE, EE_SCED_MENU,
    /* editor -> backend */
    EE_SCED_ACK=32, EE_SCED_COMMAND, EE_SCED_MOVE, EE_SCED_SELECT, EE_SCED_SET_CAMERA,
    EE_SCED_SNAPSHOT_REQUEST, EE_SCED_EDITOR_HEARTBEAT, EE_SCED_EDITOR_GOODBYE, EE_SCED_ANSWER
};

enum ee_sced_actor_flag {
    EE_SCED_ACTOR_SELECTED=1, EE_SCED_ACTOR_HIDDEN=2, EE_SCED_ACTOR_BRUSH=4, EE_SCED_ACTOR_SPECIAL=8,
    EE_SCED_ACTOR_STATIC_MESH=16
};
/* What a WINDOW is, so the editor can choose a dock tab for it. */
enum ee_sced_window_kind {
    EE_SCED_WINDOW_OTHER=0, EE_SCED_WINDOW_PROPERTIES=1, EE_SCED_WINDOW_BROWSER=2, EE_SCED_WINDOW_TOOLBAR=3,
    EE_SCED_WINDOW_BUILD=4, EE_SCED_WINDOW_NAVIGATION=5, EE_SCED_WINDOW_SURFACE=6, EE_SCED_WINDOW_SEARCH=7
};
enum ee_sced_window_flag { EE_SCED_WINDOW_VISIBLE=1, EE_SCED_WINDOW_CLOSED=2 };
/* MOVE: which fields to apply. */
enum ee_sced_move_flag { EE_SCED_MOVE_LOCATION=1, EE_SCED_MOVE_ROTATION=2, EE_SCED_MOVE_SCALE=4 };
/* MENU: an item of SCCTEd's main menu, so the editor can offer the hidden frame's commands. */
enum ee_sced_menu_flag { EE_SCED_MENU_POPUP=1, EE_SCED_MENU_SEPARATOR=2, EE_SCED_MENU_DISABLED=4, EE_SCED_MENU_CHECKED=8,
    EE_SCED_MENU_LAST=16 };
enum ee_sced_status { EE_SCED_FAILED=0, EE_SCED_DONE=1, EE_SCED_REFUSED=2, EE_SCED_MORE=3 };
enum ee_sced_ack_result { EE_SCED_ACCEPTED=0, EE_SCED_VERSION_MISMATCH=1 };

#pragma pack(push,1)
/* The header is ee_sim_header with magic EE_SCED_MAGIC and major/minor EE_SCED_MAJOR/EE_SCED_MINOR. */
typedef ee_sim_header ee_sced_header;

typedef struct ee_sced_hello {
    ee_sced_header header;
    uint64_t session_id;
    uint32_t backend_pid, capabilities;
    uint16_t min_minor, max_minor;
    char build[EE_SCED_NAME_BYTES];
} ee_sced_hello;
typedef struct ee_sced_ack {
    ee_sced_header header;
    uint64_t session_id;
    uint32_t result, editor_pid;
    uint16_t major, minor;
} ee_sced_ack;
/* A map is loaded: a full actor snapshot of this generation follows, ending with SNAPSHOT_END. */
typedef struct ee_sced_map {
    ee_sced_header header;
    uint32_t generation, actor_count;
    char name[EE_SCED_NAME_BYTES];
    char file[EE_SCED_PATH_BYTES];
} ee_sced_map;
typedef struct ee_sced_actor {
    ee_sced_header header;
    uint64_t actor_id;
    uint32_t generation, flags;
    float location[3];
    int32_t rotation[3];
    /* DrawScale * DrawScale3D */
    float scale[3];
    char name[EE_SCED_NAME_BYTES];
    char actor_class[EE_SCED_NAME_BYTES];
    /* The static mesh object path (Package.Group.Name), or empty */
    char mesh[EE_SCED_PATH_BYTES];
} ee_sced_actor;
typedef struct ee_sced_actor_removed {
    ee_sced_header header;
    uint64_t actor_id;
    uint32_t generation, reserved;
    char name[EE_SCED_NAME_BYTES];
} ee_sced_actor_removed;
typedef struct ee_sced_snapshot_end {
    ee_sced_header header;
    uint32_t generation, actor_count;
} ee_sced_snapshot_end;
/* The whole selection, in chunks: it applies when first + count == total. SELECTION and SELECT share the layout. */
typedef struct ee_sced_selection {
    ee_sced_header header;
    uint32_t generation, total, first, count;
    uint64_t actor_ids[EE_SCED_SELECTION_IDS];
} ee_sced_selection;
typedef struct ee_sced_camera {
    ee_sced_header header;
    float location[3];
    int32_t rotation[3];
    float fov_deg;
    uint32_t viewport;
} ee_sced_camera;
typedef struct ee_sced_window {
    ee_sced_header header;
    uint64_t hwnd;
    uint32_t window_id, kind, flags, reserved;
    char title[96];
    char window_class[EE_SCED_NAME_BYTES];
} ee_sced_window;
typedef struct ee_sced_result {
    ee_sced_header header;
    uint32_t request_id;
    int32_t status;
    char text[EE_SCED_TEXT_BYTES];
} ee_sced_result;
/* A modal dialog of SCCTEd waits for the user (open != 0), or was answered (open == 0). */
typedef struct ee_sced_dialog {
    ee_sced_header header;
    uint64_t hwnd;
    /* open=2 continues text, 1 completes. Button mask uses Win32 IDs as bit positions.
       An ANSWER carries the chosen ID in buttons. hwnd is an opaque dialog token. */
    uint32_t open, buttons;
    char text[EE_SCED_TEXT_BYTES];
} ee_sced_dialog;
/* Items in menu order; depth is the submenu level (0 for the menu bar). The item with EE_SCED_MENU_LAST ends the
 * list. PLUGIN MENU ID=<command_id> runs an item. */
typedef struct ee_sced_menu {
    ee_sced_header header;
    uint32_t command_id, flags, depth, index;
    char text[EE_SCED_TEXT_BYTES];
} ee_sced_menu;
typedef struct ee_sced_command {
    ee_sced_header header;
    uint32_t request_id, flags; /* EE_SCED_MORE for non-final command fragments */
    /* An UnrealEd console command, or PLUGIN COPYT3D/PASTET3D FILE=... */
    char text[440];
} ee_sced_command;
typedef struct ee_sced_move {
    ee_sced_header header;
    uint64_t actor_id;
    uint32_t request_id, flags;
    float location[3];
    int32_t rotation[3];
    float scale[3];
    char name[EE_SCED_NAME_BYTES];
} ee_sced_move;
typedef struct ee_sced_snapshot_request {
    ee_sced_header header;
    uint64_t session_id;
} ee_sced_snapshot_request;
#pragma pack(pop)

#define EE_SCED_ASSERT(name, expr) typedef char ee_sced_assert_##name[(expr) ? 1 : -1]
EE_SCED_ASSERT(hello, sizeof(ee_sced_hello)==116);
EE_SCED_ASSERT(ack, sizeof(ee_sced_ack)==52);
EE_SCED_ASSERT(map, sizeof(ee_sced_map)==264);
EE_SCED_ASSERT(actor, sizeof(ee_sced_actor)==372 && offsetof(ee_sced_actor,name)==84);
EE_SCED_ASSERT(removed, sizeof(ee_sced_actor_removed)==112);
EE_SCED_ASSERT(snapshot_end, sizeof(ee_sced_snapshot_end)==40);
EE_SCED_ASSERT(selection, sizeof(ee_sced_selection)==496 && offsetof(ee_sced_selection,actor_ids)==48);
EE_SCED_ASSERT(camera, sizeof(ee_sced_camera)==64);
EE_SCED_ASSERT(window, sizeof(ee_sced_window)==216);
EE_SCED_ASSERT(result, sizeof(ee_sced_result)==440);
EE_SCED_ASSERT(dialog, sizeof(ee_sced_dialog)==448);
EE_SCED_ASSERT(menu, sizeof(ee_sced_menu)==448);
EE_SCED_ASSERT(command, sizeof(ee_sced_command)==480);
EE_SCED_ASSERT(move, sizeof(ee_sced_move)==148);
EE_SCED_ASSERT(snapshot_request, sizeof(ee_sced_snapshot_request)==40);
EE_SCED_ASSERT(slot, sizeof(ee_sced_command)<=EE_SIM_MESSAGE_BYTES && sizeof(ee_sced_selection)<=EE_SIM_MESSAGE_BYTES);
#undef EE_SCED_ASSERT

/* FNV-1a 64 of the ASCII-lower-cased name: the actor_id of an actor. */
static inline uint64_t ee_sced_actor_id(const char* name)
{
    uint64_t hash = UINT64_C(14695981039346656037);
    for (; name && *name; ++name) {
        unsigned char c = (unsigned char)*name;
        if (c >= 'A' && c <= 'Z') c = (unsigned char)(c - 'A' + 'a');
        hash = (hash ^ c) * UINT64_C(1099511628211);
    }
    return hash;
}

#endif
