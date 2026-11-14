#include "stdafx.h"
#include "feature.hpp"
#include "scct_globals.hpp"

// SCCT never raises HUD.PostRender, so the ShowDebug exec toggles bShowDebugInfo and nothing draws it.
// The other games raise it on the viewport's canvas just before the interactions' post-render pass.

constexpr bool bShowDebug = true;

namespace
{
    constexpr ptrdiff_t Object_Name          = 0x20;
    constexpr ptrdiff_t Object_Class         = 0x24;
    constexpr ptrdiff_t Viewport_Actor       = 0x30;
    constexpr ptrdiff_t Viewport_Canvas      = 0x58;    // what MasterProcessPostRender passes as the canvas
    constexpr ptrdiff_t Canvas_CanvasUtil    = 0x80;
    constexpr ptrdiff_t CanvasUtil_Queued    = 0x1C;    // what Flush tests before drawing anything
    constexpr ptrdiff_t PlayerController_HUD = 0x474;   // myHUD

    constexpr size_t UObject_ProcessEvent = 4;

    using FNameCtor_t    = int32_t*(__thiscall*)(int32_t* self, const wchar_t* name, int32_t findType);
    using FindFunction_t = void*   (__thiscall*)(void* self, int32_t name, int32_t globalOnly);
    using ProcessEvent_t = void    (__thiscall*)(void* self, void* function, void* parms, void* result);
    using Flush_t        = void    (__thiscall*)(void* canvasUtil, int32_t force);

    SafetyHookInline g_masterProcessPostRender{};
    FNameCtor_t      g_fnameCtor = nullptr;
    FindFunction_t   g_findFunction = nullptr;
    Flush_t          g_flush = nullptr;

    bool BytesAre(uintptr_t at, std::initializer_list<uint8_t> expected)
    {
        return std::equal(expected.begin(), expected.end(), reinterpret_cast<const uint8_t*>(at));
    }

    template <typename T>
    T At(const void* object, ptrdiff_t offset)
    {
        return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(object) + offset);
    }

    const char* ClassNameOf(const void* object)
    {
        if (!scct::IsReadable(object, Object_Class + sizeof(void*)))
            return nullptr;

        auto cls = At<const void*>(object, Object_Class);
        if (!scct::IsReadable(cls, Object_Name + sizeof(int32_t)))
            return nullptr;

        return scct::NameAnsi(At<int32_t>(cls, Object_Name));
    }

    // EPlayerController spawns Engine.HUD itself, so any other class here means the offset is wrong.
    bool IsHUD(void* object)
    {
        static void* checked = nullptr;
        static bool  isHUD = false;

        if (object != checked)
        {
            checked = object;
            const char* name = ClassNameOf(object);
            isHUD = name && std::string_view(name) == "HUD";

            if (isHUD)
                spdlog::info("ShowDebug: drawing HUD {:08X}", reinterpret_cast<uintptr_t>(object));
            else
                spdlog::error("ShowDebug: myHUD {:08X} is a {}, not drawn", reinterpret_cast<uintptr_t>(object), name ? name : "?");
        }

        return isHUD;
    }

    void RaiseHUDPostRender(void* viewport)
    {
        auto actor  = viewport ? At<void*>(viewport, Viewport_Actor) : nullptr;
        auto canvas = viewport ? At<void*>(viewport, Viewport_Canvas) : nullptr;
        auto hud    = actor ? At<void*>(actor, PlayerController_HUD) : nullptr;

        if (!canvas || !hud || !IsHUD(hud))
            return;

        static int32_t postRender = 0;
        if (postRender == 0)
            g_fnameCtor(&postRender, L"PostRender", 0);

        auto function = postRender ? g_findFunction(hud, postRender, 0) : nullptr;
        if (!function)
            return;

        struct { void* Canvas; } parms{ canvas };

        auto canvasUtil = At<void*>(canvas, Canvas_CanvasUtil);
        auto queued     = canvasUtil ? At<int32_t>(canvasUtil, CanvasUtil_Queued) : 0;

        auto vtable = *static_cast<ProcessEvent_t**>(hud);
        vtable[UObject_ProcessEvent](hud, function, &parms, nullptr);

        // The loading screen presents without flushing the canvas, so the text would stay batched through the
        // load and be flushed next frame against a texture the load has freed. Only flush what the HUD added, 
        // since an older batch might already contain a freed texture from before the mission restart.
        if (canvasUtil && At<int32_t>(canvasUtil, CanvasUtil_Queued) != queued)
            g_flush(canvasUtil, 1);
    }

    void __fastcall MasterProcessPostRender_Hook(void* self, void*, void* viewport)
    {
        RaiseHUDPostRender(viewport);
        g_masterProcessPostRender.unsafe_fastcall(self, nullptr, viewport);
    }
}

FEATURE(PostInit, ShowDebug)
{
    if (!bShowDebug)
        return;

    auto postRenderCall = hook::pattern("39 59 48 74 14 39 98 EC 00 00 00 75 0C 8B 46 04 8B 48 48 50 E8 ? ? ? ? 8B 86 1C 02 00 00 8B 40 38");
    auto fnameCtor      = hook::pattern("83 EC 44 A1 ? ? ? ? 55 8B 6C 24 4C 85 ED 56");
    auto findFunction   = hook::pattern("8B 41 0C 56 8B 74 24 08 8B D6 83 E2 7F");
    auto flushCall      = hook::pattern("8B 88 80 00 00 00 6A 01 E8 ? ? ? ? 8B 46 58 8B 98 84 00 00 00");

    for (auto [what, pattern] : { std::pair{ "MasterProcessPostRender", &postRenderCall },
                                  std::pair{ "FName", &fnameCtor },
                                  std::pair{ "FindFunction", &findFunction },
                                  std::pair{ "FCanvasUtil::Flush", &flushCall } })
    {
        if (pattern->size() != 1)
        {
            spdlog::error("ShowDebug: {} not found, not installed", what);
            return;
        }
    }

    auto masterProcessPostRender = injector::GetBranchDestination(postRenderCall.get_first(0x14)).as_int();

    if (!BytesAre(masterProcessPostRender, { 0x56, 0x57, 0x8B, 0x7C, 0x24, 0x0C, 0x8B, 0x47, 0x58 }))
    {
        spdlog::error("ShowDebug: MasterProcessPostRender at {:08X} is not the expected code, not installed", masterProcessPostRender);
        return;
    }

    auto flush = injector::GetBranchDestination(flushCall.get_first(0x8)).as_int();

    if (!BytesAre(flush, { 0x83, 0xEC, 0x28, 0x56, 0x8B, 0xF1, 0x8B, 0x46, 0x1C, 0x85, 0xC0 }))
    {
        spdlog::error("ShowDebug: FCanvasUtil::Flush at {:08X} is not the expected code, not installed", flush);
        return;
    }

    g_flush        = reinterpret_cast<Flush_t>(flush);
    g_fnameCtor    = reinterpret_cast<FNameCtor_t>(fnameCtor.get_first(0));
    g_findFunction = reinterpret_cast<FindFunction_t>(findFunction.get_first(0));

    g_masterProcessPostRender = safetyhook::create_inline(reinterpret_cast<void*>(masterProcessPostRender), MasterProcessPostRender_Hook);

    spdlog::info("ShowDebug: hook at {:08X} {}", masterProcessPostRender, g_masterProcessPostRender ? "installed" : "FAILED");
}
