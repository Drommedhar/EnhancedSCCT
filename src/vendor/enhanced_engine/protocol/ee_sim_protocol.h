#ifndef EE_SIM_PROTOCOL_H
#define EE_SIM_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>
#include <float.h>

#define EE_SIM_MAGIC UINT32_C(0x4d495345)
#define EE_SIM_MAJOR 1
#define EE_SIM_MINOR 0
#define EE_SIM_MESSAGE_BYTES 512
#define EE_SIM_RING_SLOTS 256
#define EE_SIM_TRANSPORT_VERSION 1
#define EE_SIM_READY UINT32_C(0x4752494e)
#define EE_SIM_HEARTBEAT_MS 250
#define EE_SIM_TIMEOUT_MS 1500

enum ee_sim_type {
    EE_SIM_HELLO=1, EE_SIM_ACK, EE_SIM_BIND_SCENE, EE_SIM_BIND_VISUAL,
    EE_SIM_SPAWN, EE_SIM_DESTROY, EE_SIM_TRANSFORM, EE_SIM_VISIBILITY,
    EE_SIM_CAMERA, EE_SIM_LIGHT, EE_SIM_FRAME_BEGIN, EE_SIM_FRAME_END,
    EE_SIM_HEARTBEAT, EE_SIM_GOODBYE, EE_SIM_SNAPSHOT_REQUEST, EE_SIM_DEVICE_WINDOW
};
enum ee_sim_capability {
    EE_SIM_CAP_ENTITIES=1, EE_SIM_CAP_CAMERA=2, EE_SIM_CAP_LIGHTS=4,
    EE_SIM_CAP_SNAPSHOT=8, EE_SIM_CAP_DEVICE_WINDOW=16
};
#define EE_SIM_CAPABILITIES 31
enum ee_sim_result { EE_SIM_ACCEPTED=0, EE_SIM_VERSION_MISMATCH=1, EE_SIM_CAPABILITY_MISMATCH=2 };
enum ee_sim_axes { EE_SIM_RIGHT_HANDED_Y_UP=1, EE_SIM_LEFT_HANDED_Z_UP=2 };
enum ee_sim_light_kind { EE_SIM_LIGHT_REMOVE=0, EE_SIM_LIGHT_SUN=1, EE_SIM_LIGHT_AMBIENT=2, EE_SIM_LIGHT_POINT=3 };
enum ee_sim_frame_flag { EE_SIM_FULL_SNAPSHOT=1 };

#pragma pack(push,1)
typedef struct ee_sim_header {
    uint32_t magic;
    uint16_t major, minor;
    uint16_t type, reserved;
    uint32_t size;
    uint64_t sequence, time_us;
} ee_sim_header;
typedef struct ee_sim_hello {
    ee_sim_header header;
    uint64_t session_id;
    uint32_t capabilities, required_capabilities;
    uint16_t min_minor, max_minor;
    uint32_t axes;
    float meters_per_unit;
} ee_sim_hello;
typedef struct ee_sim_ack {
    ee_sim_header header;
    uint64_t session_id;
    uint32_t capabilities, result;
    uint16_t major, minor;
} ee_sim_ack;
typedef struct ee_sim_bind_scene {
    ee_sim_header header;
    char scene[240];
} ee_sim_bind_scene;
typedef struct ee_sim_bind_visual {
    ee_sim_header header;
    uint64_t entity_id;
    char visual[96];
} ee_sim_bind_visual;
typedef struct ee_sim_entity {
    ee_sim_header header;
    uint64_t entity_id;
} ee_sim_entity;
typedef struct ee_sim_transform {
    ee_sim_header header;
    uint64_t entity_id;
    float world[12];
} ee_sim_transform;
typedef struct ee_sim_visibility {
    ee_sim_header header;
    uint64_t entity_id;
    uint32_t visible;
} ee_sim_visibility;
typedef struct ee_sim_camera {
    ee_sim_header header;
    float position[3], forward[3], up[3];
    float vertical_fov_rad, near_plane, far_plane;
} ee_sim_camera;
typedef struct ee_sim_light {
    ee_sim_header header;
    uint64_t light_id;
    uint32_t kind;
    float vector[3], rgb[3], intensity;
} ee_sim_light;
typedef struct ee_sim_frame_begin {
    ee_sim_header header;
    uint64_t frame_id;
    uint32_t flags;
} ee_sim_frame_begin;
typedef struct ee_sim_frame_end {
    ee_sim_header header;
    uint64_t frame_id, producer_qpc;
} ee_sim_frame_end;
typedef struct ee_sim_snapshot_request {
    ee_sim_header header;
    uint64_t session_id;
} ee_sim_snapshot_request;
typedef struct ee_sim_device_window {
    ee_sim_header header;
    uint32_t window_id;
} ee_sim_device_window;
#pragma pack(pop)

/* Transport counters are naturally aligned 32-bit words. Use Win32 Interlocked operations. */
#pragma pack(push,4)
typedef struct ee_sim_ring {
    uint32_t write_sequence, read_sequence;
    uint8_t reserved[56];
    uint8_t slots[EE_SIM_RING_SLOTS][EE_SIM_MESSAGE_BYTES];
} ee_sim_ring;
typedef struct ee_sim_shared {
    uint32_t ready, transport_version, producer_pid, reserved0;
    uint64_t producer_creation_time;
    uint8_t reserved[40];
    ee_sim_ring updates, controls;
} ee_sim_shared;
#pragma pack(pop)

/* Typedef assertions also work in C99 and the MSVC C frontend. */
#define EE_SIM_ASSERT(name, expr) typedef char ee_sim_assert_##name[(expr) ? 1 : -1]
EE_SIM_ASSERT(float32, sizeof(float)==4 && FLT_RADIX==2 && FLT_MANT_DIG==24);
EE_SIM_ASSERT(header, sizeof(ee_sim_header)==32 && offsetof(ee_sim_header,sequence)==16);
EE_SIM_ASSERT(hello, sizeof(ee_sim_hello)==60 && offsetof(ee_sim_hello,meters_per_unit)==56);
EE_SIM_ASSERT(ack, sizeof(ee_sim_ack)==52);
EE_SIM_ASSERT(scene, sizeof(ee_sim_bind_scene)==272);
EE_SIM_ASSERT(visual, sizeof(ee_sim_bind_visual)==136);
EE_SIM_ASSERT(entity, sizeof(ee_sim_entity)==40);
EE_SIM_ASSERT(transform, sizeof(ee_sim_transform)==88 && offsetof(ee_sim_transform,world)==40);
EE_SIM_ASSERT(visibility, sizeof(ee_sim_visibility)==44);
EE_SIM_ASSERT(camera, sizeof(ee_sim_camera)==80);
EE_SIM_ASSERT(light, sizeof(ee_sim_light)==72);
EE_SIM_ASSERT(begin, sizeof(ee_sim_frame_begin)==44);
EE_SIM_ASSERT(end, sizeof(ee_sim_frame_end)==48);
EE_SIM_ASSERT(snapshot, sizeof(ee_sim_snapshot_request)==40);
EE_SIM_ASSERT(device_window, sizeof(ee_sim_device_window)==36);
EE_SIM_ASSERT(ring, sizeof(ee_sim_ring)==131136 && offsetof(ee_sim_ring,slots)==64);
EE_SIM_ASSERT(shared, sizeof(ee_sim_shared)==262336 && offsetof(ee_sim_shared,controls)==131200);
#undef EE_SIM_ASSERT

#endif
