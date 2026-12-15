#include "stdafx.h"
#include "common.hpp"
#include "game_ui.hpp"
#include "config.hpp"
#include "feature.hpp"
#include "scct_globals.hpp"
#include "vendor/enhanced_engine/sim/wire.hpp"

#include <array>
#include <cmath>
#include <d3d9.h>
#include <numbers>
#include <inipp/inipp.h>

namespace
{
    using namespace ee::sim;
    Config::Value presenter("EngineBridge", "GameUI", false);
    Config::Value enabled("EngineBridge", "Enabled", false);
    Config::String channelName("EngineBridge", "Channel", "EnhancedEngine");
    Config::String mapping("EngineBridge", "MappingFile", "lighthouse.ini");
    Config::Value diagnostics("EngineBridge", "Diagnostics", false);

    using Object = const uint8_t*;
    enum class Role { Ignore, Player, Pawn, Mover };

    struct Pose
    {
        uint64_t id;
        Role role;
        float position[3];
        int rotation[3];
        bool visible;
    };

    struct Frame
    {
        uint64_t tick;
        float ambient;
        double interval;
        ee_sim_camera camera;
        float view[16], projection[16];
        Pose actors[32];
        unsigned count;
        uint32_t deviceWindow;
    };

    template<class T>
    T Field(Object object, size_t offset)
    {
        T result{};
        if (object)
            std::memcpy(&result, object + offset, sizeof result);
        return result;
    }

    uint32_t DeviceWindow(Object viewport)
    {
        constexpr size_t Viewport_RenDev = 0x60;
        constexpr size_t RenDev_Direct3D = 0x4D3C;
        auto device = Field<IDirect3DDevice9*>(Field<Object>(viewport, Viewport_RenDev), RenDev_Direct3D);
        if (!device)
            return 0;
        HWND window = nullptr;
        IDirect3DSwapChain9* swap = nullptr;
        if (SUCCEEDED(device->GetSwapChain(0, &swap)) && swap)
        {
            D3DPRESENT_PARAMETERS parameters{};
            if (SUCCEEDED(swap->GetPresentParameters(&parameters)))
                window = parameters.hDeviceWindow;
            swap->Release();
        }
        if (!window)
        {
            D3DDEVICE_CREATION_PARAMETERS parameters{};
            if (SUCCEEDED(device->GetCreationParameters(&parameters)))
                window = parameters.hFocusWindow;
        }
        return static_cast<uint32_t>(reinterpret_cast<UINT_PTR>(GetAncestor(window, GA_ROOT)));
    }

    // Only used during the guarded walk on the game's render thread.
    const char* Name(Object object)
    {
        const auto& names = scct::FNameNames;
        int index = Field<int>(object, 0x20);
        if (index < 0 || index >= names.ArrayNum)
            return "";
        auto entry = static_cast<const char**>(names.Data)[index];
        return entry ? entry + scct::FNameEntry_AnsiName : "";
    }

    struct ActorFields
    {
        unsigned rotation = 0, hidden = 0, mask = 0;

        void Resolve(Object type)
        {
            for (int i = 0; type && i < 64; ++i, type = Field<Object>(type, 0x28))
            {
                if (std::strcmp(Name(type), "Actor"))
                    continue;
                auto property = Field<Object>(type, 0x48);
                for (int j = 0; property && j < 4096; ++j, property = Field<Object>(property, 0x2c))
                {
                    auto offset = Field<uint16_t>(property, 0x44);
                    if (offset >= 0x240)
                        continue;
                    if (!std::strcmp(Name(property), "Rotation"))
                        rotation = offset;
                    if (!std::strcmp(Name(property), "bHidden"))
                    {
                        hidden = offset;
                        mask = Field<unsigned>(property, 0x54);
                    }
                }
                break;
            }
        }
    };

    Role Classify(Object type)
    {
        struct Entry { int name; Role role; };
        static Entry cache[2048]{};
        int index = Field<int>(type, 0x20);
        auto& entry = cache[unsigned(index) % std::size(cache)];
        if (entry.name == index)
            return entry.role;
        Role role = Role::Ignore;
        for (int i = 0; type && i < 64; ++i, type = Field<Object>(type, 0x28))
        {
            auto name = Name(type);
            if (!std::strcmp(name, "Pawn"))
                role = Role::Pawn;
            if (!std::strcmp(name, "Mover"))
                role = Role::Mover;
        }
        entry = { index, role };
        return role;
    }

    uint64_t ActorId(Object actor)
    {
        uint64_t hash = 14695981039346656037ull;
        auto name = Name(actor);
        for (int i = 0; i < 1024 && name[i]; ++i)
            hash = (hash ^ uint8_t(name[i])) * 1099511628211ull;
        return hash;
    }

    bool CaptureActors(Object controller, Frame& frame)
    {
        auto player = Field<Object>(controller, 0x2b4);
        auto level = Field<Object>(static_cast<Object>(scct::GEngine), 0x17c);
        auto actors = Field<Object*>(level, 0x28);
        int count = Field<int>(level, 0x2c);
        if (!player || !actors || count < 1 || count > 65536)
            return false;

        static ActorFields fields;
        if (!fields.rotation || !fields.mask)
            fields.Resolve(Field<Object>(player, 0x24));
        if (!fields.rotation || !fields.mask)
            return false;

        // Reserve the first slot for the controlled pawn regardless of level order.
        for (int i = -1; i < count && frame.count < std::size(frame.actors); ++i)
        {
            auto actor = i < 0 ? player : actors[i];
            if (!actor || (i >= 0 && actor == player) || (Field<unsigned>(actor, 0x1c) & 0x00800002))
                continue;
            Role role = i < 0 ? Role::Player : Classify(Field<Object>(actor, 0x24));
            if (role == Role::Ignore)
                continue;
            Pose& pose = frame.actors[frame.count];
            std::memcpy(pose.position, actor + 0xe8, sizeof pose.position);
            float distance2 = 0;
            for (int axis = 0; axis < 3; ++axis)
            {
                float d = pose.position[axis] - frame.camera.position[axis];
                distance2 += d*d;
            }
            if (!std::isfinite(distance2) || (i >= 0 && distance2 > 6000.f * 6000.f))
                continue;
            pose.id = ActorId(actor);
            if (!pose.id || std::any_of(frame.actors, frame.actors + frame.count,
                [&](const Pose& other) { return pose.id == other.id; }))
                continue;
            pose.role = role;
            pose.visible = !(Field<unsigned>(actor, fields.hidden) & fields.mask);
            std::memcpy(pose.rotation, actor + fields.rotation, sizeof pose.rotation);
            ++frame.count;
        }
        // Pawn.LuminosityFactor is a local brightness sample in [0,255].
        float light = Field<float>(player, 0x264);
        frame.ambient = std::isfinite(light) ? std::clamp(light / 255.f, 0.f, 1.f) : 0.f;
        return frame.count && frame.actors[0].role == Role::Player;
    }

    bool Capture(Object node, Frame& frame)
    {
        auto viewport = Field<Object>(node, 4);
        auto client = Field<Object>(static_cast<Object>(scct::GEngine), 0x44);
        auto views = Field<Object*>(client, 0x2c);
        if (!viewport || !views || Field<int>(client, 0x30) <= 0 || viewport != views[0])
            return false;
        auto& camera = frame.camera;
        auto& p = frame.projection;
        std::memcpy(frame.view, node + 0x0c, sizeof frame.view);
        std::memcpy(p, node + 0x8c, sizeof p);
        std::memcpy(camera.position, node + 0x1cc, sizeof camera.position);
        // Row-vector perspective, D3D depth [0,1]. Leave the LH Z-up basis in wire units.
        if (!(p[5] > 0 && p[11] > 0 && p[10] > 0 && p[14] < 0))
            return false;
        for (int axis = 0; axis < 3; ++axis)
        {
            camera.forward[axis] = frame.view[axis * 4 + 2];
            camera.up[axis] = frame.view[axis * 4 + 1];
        }
        camera.vertical_fov_rad = 2 * std::atan(p[11] / p[5]);
        camera.near_plane = -p[14] / p[10];
        camera.far_plane = p[10] > p[11] ? -p[14] / (p[10] - p[11]) : 1048576.f;
        frame.tick = GetTickCount64();
        frame.deviceWindow = DeviceWindow(viewport);
        return CaptureActors(Field<Object>(viewport, 0x30), frame);
    }

    bool TryCapture(Object node, Frame& frame)
    {
        __try { return Capture(node, frame); }
        __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ?
                  EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
        {
            return false;
        }
    }

    ee_sim_transform Transform(const Pose& pose)
    {
        constexpr float radians = std::numbers::pi_v<float> / 32768;
        float pitch = int16_t(pose.rotation[0]) * radians;
        float yaw = int16_t(pose.rotation[1]) * radians;
        float roll = int16_t(pose.rotation[2]) * radians;
        float cp = std::cos(pitch), sp = std::sin(pitch);
        float cy = std::cos(yaw), sy = std::sin(yaw);
        float cr = std::cos(roll), sr = std::sin(roll);
        return { {}, pose.id, {
            cp*cy, cp*sy, sp,
            sr*sp*cy-cr*sy, sr*sp*sy+cr*cy, -sr*cp,
            -cr*sp*cy-sr*sy, sr*cy-cr*sp*sy, cr*cp,
            pose.position[0], pose.position[1], pose.position[2] } };
    }

    struct Settings
    {
        std::wstring base;
        ee_sim_bind_scene scene{};
        float meters;
        inipp::Ini<char>::Section visuals;
        bool record = diagnostics;

        Settings()
        {
            base = channelBase({channelName.text.begin(), channelName.text.end()});
            std::ifstream input(sAsiPath / std::filesystem::path(std::u8string(mapping.text.begin(), mapping.text.end())));
            ensure(input.good(), "Cannot open bridge mapping");
            inipp::Ini<char> ini;
            ini.parse(input);
            ensure(ini.errors.empty(), "Invalid bridge mapping");
            auto& file = ini.sections["Scene"]["File"];
            ensure(!file.empty() && file.size() < sizeof scene.scene, "Invalid scene path");
            strcpy_s(scene.scene, file.c_str());
            meters = std::stof(ini.sections["Scene"]["MetersPerUnit"]);
            ensure(meters > 0 && std::isfinite(meters), "Invalid world scale");
            visuals = std::move(ini.sections["Visuals"]);
            for (const auto& [key, name] : visuals)
                ensure(!name.empty() && name.size() < sizeof(ee_sim_bind_visual::visual), "Invalid visual name");
            for (auto key : { "Player", "Pawn", "Mover" })
                ensure(visuals.contains(key), "Missing visual role");
        }

        const char* Visual(const Pose& pose) const
        {
            auto entry = visuals.find(std::to_string(pose.id));
            if (entry != visuals.end())
                return entry->second.c_str();
            return visuals.at(pose.role == Role::Player ? "Player" :
                              pose.role == Role::Pawn ? "Pawn" : "Mover").c_str();
        }
    };

    constexpr unsigned Capabilities = EE_SIM_CAP_ENTITIES | EE_SIM_CAP_CAMERA | EE_SIM_CAP_LIGHTS | EE_SIM_CAP_SNAPSHOT;

    class Stream
    {
        const Settings& settings;
        Channel channel;
        uint64_t session = 0, sequence = 0, control = 0, heartbeat = 0, time = 0;
        bool snapshot = true;
        bool shareWindow = false;
        Frame previous{};

        template<class T>
        void Send(uint16_t type, T message)
        {
            auto packet = encode(message, type, ++sequence);
            std::memcpy(packet.data() + offsetof(ee_sim_header, time_us), &time, sizeof time);
            ensure(channel.publish(packet), "Simulation ring capacity exceeded");
        }

        void Controls()
        {
            Packet packet;
            for (unsigned i = 0; i < EE_SIM_RING_SLOTS && channel.response(packet); ++i)
            {
                auto h = header(packet);
                ensure(h.sequence == ++control && h.major == EE_SIM_MAJOR && h.minor == EE_SIM_MINOR,
                       "Invalid simulation control header");
                if (control == 1)
                {
                    auto ack = read<ee_sim_ack>(packet);
                    ensure(h.type == EE_SIM_ACK && ack.session_id == session && ack.result == EE_SIM_ACCEPTED &&
                           ack.major == EE_SIM_MAJOR && ack.minor == EE_SIM_MINOR &&
                           (ack.capabilities & Capabilities) == Capabilities, "Simulation negotiation refused");
                    shareWindow = (ack.capabilities & EE_SIM_CAP_DEVICE_WINDOW) != 0;
                }
                else
                {
                    ensure(h.type == EE_SIM_SNAPSHOT_REQUEST && read<ee_sim_snapshot_request>(packet).session_id == session,
                           "Invalid simulation snapshot request");
                    snapshot = true;
                }
            }
        }

        bool Changed(const Frame& frame) const
        {
            if (previous.count != frame.count)
                return true;
            for (unsigned i = 0; i < frame.count; ++i)
                if (previous.actors[i].id != frame.actors[i].id || previous.actors[i].role != frame.actors[i].role)
                    return true;
            return false;
        }

    public:
        explicit Stream(const Settings& config) : settings(config) {}

        bool NeedsSnapshot() const { return snapshot; }

        bool Ready()
        {
            if (!session)
            {
                if (!channel.create(settings.base))
                    return false;
                session = qpc();
                Send(EE_SIM_HELLO, ee_sim_hello{ {}, session, Capabilities | EE_SIM_CAP_DEVICE_WINDOW, Capabilities, 0,
                     EE_SIM_MINOR, EE_SIM_LEFT_HANDED_Z_UP, settings.meters });
            }
            Controls();
            time = uint64_t(elapsedMs(session) * 1000);
            if (control && time - heartbeat >= 150000 && channel.behind() < EE_SIM_RING_SLOTS)
            {
                Send(EE_SIM_HEARTBEAT, ee_sim_header{});
                heartbeat = time;
            }
            // Only queue one complete frame. The worker keeps the latest capture under backpressure.
            return control >= 2 && !channel.behind();
        }

        void Publish(const Frame& frame, uint64_t id)
        {
            static_assert(4 * std::size(Frame{}.actors) + 6 <= EE_SIM_RING_SLOTS);
            snapshot |= Changed(frame);
            Send(EE_SIM_FRAME_BEGIN, ee_sim_frame_begin{ {}, id, snapshot ? EE_SIM_FULL_SNAPSHOT : 0u });
            if (snapshot)
                Send(EE_SIM_BIND_SCENE, settings.scene);
            if (shareWindow && (snapshot || frame.deviceWindow != previous.deviceWindow))
            {
                Send(EE_SIM_DEVICE_WINDOW, ee_sim_device_window{ {}, frame.deviceWindow });
                if (settings.record)
                    spdlog::info("EngineBridge: D3D9 device window {}", frame.deviceWindow);
            }
            for (unsigned i = 0; i < frame.count; ++i)
            {
                const auto& pose = frame.actors[i];
                if (snapshot)
                {
                    ee_sim_bind_visual bind{ {}, pose.id };
                    strcpy_s(bind.visual, settings.Visual(pose));
                    Send(EE_SIM_BIND_VISUAL, bind);
                    Send(EE_SIM_SPAWN, ee_sim_entity{ {}, pose.id });
                }
                Send(EE_SIM_TRANSFORM, Transform(pose));
                Send(EE_SIM_VISIBILITY, ee_sim_visibility{ {}, pose.id, pose.visible });
            }
            Send(EE_SIM_LIGHT, ee_sim_light{ {}, 1, EE_SIM_LIGHT_AMBIENT, {},
                 { 1.f, 1.f, 1.f }, frame.ambient });
            Send(EE_SIM_CAMERA, frame.camera);
            Send(EE_SIM_FRAME_END, ee_sim_frame_end{ {}, id, qpc() });
            previous = frame;
            snapshot = false;
        }
    };

    struct Bridge
    {
        Settings settings;
        Handle wake;
        SRWLOCK lock = SRWLOCK_INIT;
        Frame latest{};
        uint64_t generation = 0;
        std::ofstream trace;

        Bridge()
        {
            wake.reset(CreateEventW(nullptr, FALSE, FALSE, nullptr));
            ensure(wake.get() != nullptr, "Cannot create bridge wake event");
            if (settings.record)
            {
                trace.open(sAsiPath / "EngineBridge.csv");
                ensure(trace.good(), "Cannot create diagnostics file");
                trace.precision(9);
            }
        }

        void Record(const Frame& frame, uint64_t id, bool sent)
        {
            const auto& player = frame.actors[0];
            trace << frame.tick << ',' << id << ',' << sent << ',' << frame.count << ',' << player.id;
            for (float v : player.position) trace << ',' << v;
            for (float v : frame.view) trace << ',' << v;
            for (float v : frame.projection) trace << ',' << v;
            for (float v : frame.camera.position) trace << ',' << v;
            for (float v : frame.camera.forward) trace << ',' << v;
            for (float v : frame.camera.up) trace << ',' << v;
            trace << ',' << frame.camera.vertical_fov_rad << ',' << player.visible
                  << ',' << frame.interval << ',' << frame.ambient;
            auto pose = Transform(player);
            for (float v : pose.world) trace << ',' << v;
            for (unsigned i = 1; i < frame.count; ++i)
                trace << ',' << frame.actors[i].id << ',' << int(frame.actors[i].role);
            trace << '\n' << std::flush; // Preserve complete samples when the harness stops the process.
        }

        void Run()
        {
            auto receiver = settings.base + L".receiver";
            std::unique_ptr<Stream> stream;
            uint64_t recorded = 0, sent = 0;
            bool refused = false;
            for (;;)
            {
                WaitForSingleObject(wake.get(), 50);
                AcquireSRWLockShared(&lock);
                auto frame = latest;
                auto id = generation;
                ReleaseSRWLockShared(&lock);
                if (HANDLE mutex = OpenMutexW(SYNCHRONIZE, FALSE, receiver.c_str()))
                {
                    CloseHandle(mutex);
                    try
                    {
                        if (!refused && !stream)
                            stream = std::make_unique<Stream>(settings);
                        if (stream && stream->Ready() && id && (sent != id || stream->NeedsSnapshot()))
                        {
                            stream->Publish(frame, id);
                            sent = id;
                        }
                    }
                    catch (const std::exception& e)
                    {
                        spdlog::error("EngineBridge: {}", e.what());
                        stream.reset();
                        refused = true;
                    }
                }
                else
                {
                    stream.reset();
                    refused = false;
                    sent = 0;
                }
                if (settings.record && id != recorded)
                {
                    Record(frame, id, id == sent);
                    recorded = id;
                }
            }
        }
    };

    SafetyHookInline render;
    Bridge* bridge = nullptr;

    int __cdecl RenderLevel(Object node, void* renderer, int flags)
    {
        static thread_local unsigned depth = 0;
        if (++depth == 1)
        {
            static uint64_t previousTick = 0;
            Frame frame{};
            if (bridge->settings.record)
            {
                auto now = qpc();
                if (previousTick)
                    frame.interval = elapsedMs(previousTick);
                previousTick = now;
            }
            if (TryCapture(node, frame) && TryAcquireSRWLockExclusive(&bridge->lock))
            {
                bridge->latest = frame;
                ++bridge->generation;
                ReleaseSRWLockExclusive(&bridge->lock);
                SetEvent(bridge->wake.get());
            }
        }
        int result = render.ccall<int>(node, renderer, flags);
        --depth;
        return result;
    }

    DWORD WINAPI Worker(void* context)
    {
        try { static_cast<Bridge*>(context)->Run(); }
        catch (const std::exception& e) { spdlog::error("EngineBridge: {}", e.what()); }
        return 0;
    }
}

FEATURE(PreInit, EngineBridge)
{
    if (presenter)
    {
        try { GameUI::Install(channelName.text, diagnostics != 0); }
        catch (const std::exception& e) { spdlog::error("GameUI: {}", e.what()); }
    }
    if (!enabled)
        return;
    try
    {
        auto site = hook::pattern("81 EC E4 03 00 00 53 55 56 8B B4 24 F4 03 00 00 8B 86 1C 02 00 00");
        ensure(site.size() == 1, "RenderLevel pattern missing or ambiguous");
        auto state = std::make_unique<Bridge>();
        bridge = state.get();
        render = safetyhook::create_inline(site.get_first(), RenderLevel);
        ensure(bool(render), "RenderLevel hook failed");
        Handle worker;
        worker.reset(CreateThread(nullptr, 0, Worker, bridge, 0, nullptr));
        if (!worker.get())
        {
            render = {};
            throw std::runtime_error("Worker creation failed");
        }
        state.release(); // The ASI, hook and worker live until process termination.
        spdlog::info("EngineBridge: enabled");
    }
    catch (const std::exception& e)
    {
        spdlog::error("EngineBridge: {}", e.what());
    }
}
