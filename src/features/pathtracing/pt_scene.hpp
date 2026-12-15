#pragma once

// Contract between the capture side (engine hooks) and the D3D12 backend. See docs/PathTracing.md.
// Matrices follow the engine and D3D9 convention: row vectors, v' = v * M, translation in the 4th row.
// Unreal units and the engine's world space (Z up) are kept as is.

#include "pt_raster.hpp"

#include <d3d9.h>
#include <cmath>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <vector>

namespace pt
{
    struct Float3 { float x, y, z; };
    struct Float4 { float x, y, z, w; };
    struct Float4x4 { float m[4][4]; };

    // Inverse of a row-vector affine transform (3x3 linear part + translation row)
    bool InverseAffine(const Float4x4& m, Float4x4& out);
    // The row of a linear form on homogeneous points p, re-expressed for points q with p = q * m
    Float4 Pullback(const Float4x4& m, const Float4& row);

    // EGoggle.SwitchVisionMode passes these render-map values to SetCameraMode.
    enum class VisionMode : uint32_t { Normal = 5, Thermal = 10, Night = 11, EMF = 42 };

    constexpr bool UsesSensorMaterials(VisionMode mode)
    {
        return mode == VisionMode::Thermal || mode == VisionMode::EMF;
    }

    // The camera the game draws the sky zone with: its own place in the level, looking where the main view looks
    struct SkyCamera
    {
        bool     valid = false;
        Float3   origin{};        // world space
        Float4x4 fromMain{};      // a main view direction (row vector, w = 0) to the sky camera's
        // The fog the game draws the zone with (its world shaders' b13: pt_capture.cpp CaptureSkyDraw), taken as it is in
        // the camera's view in every direction: a point's fog coordinate u = fogShape[1] + its distance * fogShape[0],
        // its factor sat(sat(u) * fogShape[2] + fogShape[3]), the colour blended towards in the game's gamma space
        bool     fog = false;
        float    fogShape[4]{};
        float    fogColour[3]{};
    };

    struct Camera
    {
        Float4x4 worldToView{};   // the engine's WorldToCamera
        Float4x4 viewToClip{};    // the engine's CameraToScreen (D3D projection)
        Float3   position{};      // world space
        uint32_t width = 0;       // viewport of the main view, in pixels
        uint32_t height = 0;
        uint32_t x = 0, y = 0;
        bool     valid = false;
        VisionMode vision = VisionMode::Normal;
        SkyCamera sky;            // from the previous frame's sky zone view
    };

    enum class Blend : uint8_t
    {
        Opaque,
        Masked,        // alpha test; alphaRef is the cutoff
        Translucent,   // never traced, listed so the backend can count them
        Additive,
        Modulate,
        Decal,         // alpha-blended over opaque geometry: traced with stochastic coverage, casts no shadows
    };

    // How the game lights a glass surface's base pass. Unknown: traced lights and the zone's ambient. Otherwise as its
    // vertex shader does: its ambient (VS c28) and its four lights (GlassVertexLights).
    enum class GlassLighting : uint8_t { Unknown, GameLit, GameUnlit };

    // The four point lights of the game's glass vertex shader (vs_1_1), per vertex: each adds its colour (c24..c27) times
    // max(c4.x r + c4.y r^2 + c4.z r + bias, c0.x) * max(N.L, c5.y N.L), r = min(1 / (distance * c1.x * c7.w), c4.w).
    // Positions in world space (the shader has them in the object's), the bias in w.
    struct GlassVertexLights
    {
        Float4 position[4]{};   // c20..c23
        Float4 colour[4]{};     // c24..c27
        Float4 falloff{};       // c4
        Float4 shape{};         // the distance scale per world unit, the normal scale c5.x, the back side c5.y, the floor c0.x
    };

    // A vertex attribute: D3DDECLTYPE_UNUSED marks a missing one
    struct Attribute
    {
        uint8_t     stream = 0;               // index into DrawPacket::streams
        uint16_t    offset = 0;               // bytes from the start of a vertex in that stream
        D3DDECLTYPE type   = D3DDECLTYPE_UNUSED;
    };

    // A vertex stream as bound with SetStreamSource
    struct Stream
    {
        IDirect3DVertexBuffer9* buffer = nullptr;
        uint32_t offset = 0;   // bytes
        uint32_t stride = 0;
    };

    constexpr size_t MaxStreams = 4;

    // Vertex constants c36..c255, three float4 rows per bone.
    constexpr uint32_t MaxPaletteRows = ((256 - 36) / 3) * 3;
    using SkinPalette = std::vector<Float4>;

    struct DrawPacket
    {
        // Identity for BLAS caching. Equal key and revision means the same object-space triangles.
        uint64_t geometryKey = 0;
        // Layout-independent draw identity (VB/IB + range + quantized localToWorld) for multi-pass deduplication and persistent caching.
        uint64_t instanceKey = 0;
        uint32_t revision    = 0;
        bool     dynamic     = false;   // contents change per frame: gather now, never cache
        bool     surveyed    = false;   // from the survey render (pt_capture.cpp): the game did not draw it this frame
        bool     sm3Material = false;   // true when populated by DrawBasicSM3
        bool     sky         = false;   // in the sky zone (pt_capture.cpp): only rays that leave the world see it
        bool     skyDome     = false;   // of the sky zone, its dome (sky and clouds): the physical sky replaces it
        bool     skyGlow     = false;   // of the dome, a moon's glow the game painted (pt_capture.cpp SkyGlow)
        bool     skyFog      = false;   // the game fogs it (SkyCamera::fog)

        // Geometry as bound in D3D9 at the draw
        Stream    streams[MaxStreams];
        Attribute position;
        Attribute normal;
        Attribute texcoord;
        Attribute blendIndices, blendWeights;
        // Glass whose vertex shader reads the vertex colour (pt_capture.cpp CaptureTranslucentDraw): the game's base pass
        // adds it to its lights and takes its alpha as opacity. Traced per vertex.
        Attribute color;
        std::shared_ptr<const SkinPalette> palette;
        Float4    texcoordU{ 1, 0, 0, 0 };
        Float4    texcoordV{ 0, 1, 0, 0 };
        Float4    normalUvU{ 1, 0, 0, 0 };
        Float4    normalUvV{ 0, 1, 0, 0 };
        // The game's ocean grid (pt_capture.cpp OceanGrid): the position stream holds grid points (u, v), which its vertex
        // shader places at (gridRows[0] . (u, v, 1), gridRows[1] . (u, v, 1)), clamped to gridRows[2] (min x, min y, max x,
        // max y), in the object's space. Its waves are left out: they average to nothing, and own water has its own.
        bool      grid = false;
        Float4    gridRows[3]{};

        IDirect3DIndexBuffer9* indexBuffer = nullptr;
        D3DFORMAT indexFormat = D3DFMT_INDEX16;
        D3DPRIMITIVETYPE primitive = D3DPT_TRIANGLELIST;
        int32_t  baseVertex   = 0;
        uint32_t minIndex     = 0;
        uint32_t numVertices  = 0;
        uint32_t startIndex   = 0;
        uint32_t primitiveCount = 0;

        Float4x4 localToWorld{};

        // Material
        uint64_t materialHash = 0;
        std::string materialName;
        IDirect3DBaseTexture9* albedo = nullptr;
        IDirect3DBaseTexture9* normalMap = nullptr;
        bool normalMapRendered = false;   // a render target the game redraws every frame (a puddle's ripples): copied each frame
        bool normalUvFromPosition = false;   // normalUvU/V map the object-space position (x, y, z, 1), not the texcoord
        // Glass: the environment passes the game drew over it, 1 one with a normal map of its own, 2 one with a rendered
        // normal map (a puddle draws both, each adding its cubemap)
        uint8_t environmentPasses = 0;
        IDirect3DBaseTexture9* specularMap = nullptr;
        IDirect3DBaseTexture9* emissiveMap = nullptr;
        IDirect3DBaseTexture9* heightMap = nullptr;
        float    heightScale = 0.0f;
        // The game's parallax (world PS b15, c4): offset = (height * x - y) * normalize(view * (z, z, w)).xy; w 0 without it
        Float4   parallax{ 0, 0, 0, 0 };
        Float4   tint{ 1, 1, 1, 1 };
        Float3   emissive{ 0, 0, 0 };
        float    emissiveMaskScale = 0.0f;
        // Drawn with the game's unlit shader (pt_raster.cpp UnlitShader): it shows texture * unlitColour (PS c0, gamma
        // units) whatever lights it, which is the light it gives
        bool     unlit = false;
        Float3   unlitColour{ 0, 0, 0 };
        // A glowing surface, a light of the emissive lighting (Lights::EmissiveLighting): drawn through an
        // SCX_glow_material, or an SCX_particle_material that adds light (ONE/ONE, or the lighten blend ONE/INVSRCCOLOR).
        // It gives glowTexture * glowColour (linear) as light, as the material's bytes give them (pt_material.cpp).
        // glowOnly: that pass is all there is of it, no surface of its own under it (a glow card, a light beam, a particle,
        // Sam's goggles' lights): no ray meets it, it only lights.
        bool     glow = false;
        bool     glowOnly = false;
        bool     glowParticle = false;
        // A fog source (FogSource.<material>, pt_volume_fog.hpp): the game's hidden fog, mist or beam draw, which adds
        // fogDensity (extinction per 1000 units, times its vertices' alpha) to the volumetric fog where it is; no ray
        // meets it. fogThickness: a flat sheet's depth in units (0: its own shape)
        bool     fogSource = false;
        float    fogDensity = 0.0f;
        float    fogThickness = 0.0f;
        bool     glowSideFade = false;   // SCX_glow_material.bSideFade: it fades where it is seen edge-on
        Float3   glowColour{ 0, 0, 0 };
        IDirect3DBaseTexture9* glowTexture = nullptr;
        // Its material's glow texture is the engine's flat stand-in (a few texels of one colour): its light is its glow
        // colour alone, whatever texture the pass has bound
        bool     glowFlat = false;
        // Its material has an entry that may make its meshes lamps (pt_emit_settings.hpp Names: a material that does not
        // glow named a lamp, or one with "inside"): the middle of this mesh in its own space and how far its vertices
        // reach from it, for the light that stands there (pt_backend_scene.cpp SurfaceLights). lampMiddle false: its
        // vertices could not be read, the light stands at its origin
        bool     lampNamed = false;
        bool     lampMiddle = false;
        Float3   lampCentre{};
        float    lampRadius = 0.0f;
        // The game actor that places it (a swinging lamp: pt_lights.cpp ActorOf) and that actor's pose at the draw (rows:
        // its axes, then its Location): while the game does not draw it, it moves on with the actor (ActorPose)
        const void* actor = nullptr;
        Float4x4 actorPose{};
        float    specularStrength = 0.18f;         // baseline dielectric sheen when non-basic material
        float    specularExponent = 12.0f;         // native Blinn exponent -> PBR roughness
        Float3   specularColor{ 1, 1, 1 };         // glass: the colour of the game's environment (cubemap) pass
        Float4   envFresnel{ 0, 1, 0, 0 };         // glass: that pass's Fresnel, sat((1 - N.V)^5 * x + y); x 0 without
        float    specularMaskScale = 0.0f;
        float    specularExponentScale = 0.0f;
        float    envReflectivity = 0.0f;           // 0..1 from SCX_basic_material Environment / WaterLevel
        float    wetness = 0.0f;                   // 0..1 from StateWet/StateRain WaterLevel
        bool     deepWater = false;                // glass the game walks as SURFACE_MediumWater: water objects stand in
        uint32_t specularChannel = 2;              // 0=R, 1=G, 2=B, 3=Normal.A
        uint32_t materialType = 0;                 // 0=world, 1=character, 2=reflective/metal
        Blend    blend     = Blend::Opaque;
        float    alphaRef  = 0.5f;
        bool     twoSided  = false;
        bool     mirror    = false;                // SCX_reflection_material: true planar mirror / chrome
        float    surfaceOffset = 0.0f;             // decals: push gathered vertices along their normal (Unreal units)
        // Glass: the surface it lies on, shared by every glass material the game layers over the same mesh (the
        // lighthouse beach's wave layers), and its place in the game's drawing order among them
        uint64_t layerGroup = 0;
        uint32_t layerOrder = 0;
        // Glass: the lighting the game's base pass gave it (pt_capture.cpp GlassPass), its ambient (VS c28) included
        GlassLighting glassLighting = GlassLighting::Unknown;
        Float3   glassAmbient{};
        GlassVertexLights glassLights{};   // glass: the four lights its base pass adds, with glassAmbient
    };

    // Surface: a glowing surface's light, the emissive lighting's (pt_backend_scene.cpp SurfaceLights; LightRecord kind 3)
    enum class LightKind : uint8_t { Point, Spot, Directional, Surface };

    enum LightReceiver : uint32_t { WorldReceiver = 1, CharacterReceiver = 2, AllReceivers = 3 };

    struct Light
    {
        LightKind kind = LightKind::Point;
        Float3   position{};       // world space, unused for Directional
        Float3   direction{};      // unit, the direction light travels; Spot and Directional
        Float3   color{};          // linear RGB, brightness already multiplied in
        Float3   specularColor{};
        float    radius = 0.0f;    // local diffuse influence in Unreal units
        float    specularRadius = 0.0f;
        float    sourceRadius = 12.0f; // physical emitter radius for soft area shadows
        float    cosInner = 1.0f;  // Spot cone
        float    cosOuter = 0.0f;
        bool     castShadows = true;
        bool     enableSpecular = true;
        bool     followsActor = false;   // placed by the lamp actor it is based on
        Float4x4 toPlaced{};             // with followsActor: from where the light is to where the game has it
        uint32_t receiverMask = AllReceivers;
        const void* actor = nullptr;     // the Light actor: the same light from frame to frame (the light visibility cache)
        // Surface: how much the surface faces one way (0 a bulb .. 1 a flat panel, about direction); with beam its
        // light is a cone about direction instead (cosInner, cosOuter)
        float    facing = 0.0f;
        bool     beam = false;
        // Surface: the square of the distance within which its light stops growing as the square of the distance has it
        // (a white surface beside the lamp shows no more than EmitNearLimit); 0: no limit
        float    nearSquared = 0.0f;
        // How much it lights the volumetric fog, times what it would after FogLightMax (its entry's "fog"); 1 for every
        // light but a glowing surface's with such an entry
        float    fogScale = 1.0f;
    };

    // The zone each static mesh of the level stands in, by its StaticMeshActor's Location (an instance's world anchor)
    struct MeshZones
    {
        std::unordered_map<uint64_t, const void*> at;   // nullptr: meshes of more than one zone stand there
        // Where the level's stand-ins stand: low-detail models of what is near (a mesh named ...MOCKUP..., the lighthouse
        // beach's SM_MOCKUP_Fort over the real fort), which the game draws only from afar
        std::unordered_set<uint64_t> standIns;

        static uint64_t Key(Float3 p)
        {
            auto axis = [](float v) { return static_cast<uint64_t>(std::llround(v) + (1 << 20)) & 0x1fffff; };
            return axis(p.x) | (axis(p.y) << 21) | (axis(p.z) << 42);
        }

        // The zone of the mesh at p; nullptr if no single zone is known there
        const void* Find(Float3 p) const
        {
            const auto it = at.find(Key(p));
            return it == at.end() ? nullptr : it->second;
        }

        bool StandIn(Float3 p) const
        {
            return standIns.contains(Key(p));
        }

        // With loose meshes on (pt_loose_assets.cpp): the static mesh (Package.Group.Name) each StaticMeshActor stands
        // with, by where it stands; empty where meshes of more than one name stand
        std::unordered_map<uint64_t, std::string> meshNames;

        const std::string* MeshAt(Float3 p) const
        {
            const auto it = meshNames.find(Key(p));
            return it == meshNames.end() || it->second.empty() ? nullptr : &it->second;
        }
    };

    struct Environment
    {
        const void* zone = nullptr;                   // the ZoneInfo the camera is in
        std::shared_ptr<const MeshZones> meshZones;   // made once per level
        Float3 ambient{ 0.015f, 0.02f, 0.03f };
        Float3 skyZenith{ 0.02f, 0.035f, 0.065f };
        Float3 skyHorizon{ 0.06f, 0.08f, 0.11f };
        Float3 fogColor{ 0.0f, 0.0f, 0.0f };
        float  fogStart = 0.0f;
        float  fogEnd = 0.0f;
        float  fogDensity = 0.0f;
        bool   interiorZone = false;
    };

    // A projected spot light of SCCT's world shader: the texture it casts (Light.SpotTexture, which also shapes the
    // cone) and how the game projects it
    struct SpotCookie
    {
        Float3 position{};   // where the game lights from, world space
        IDirect3DBaseTexture9* texture = nullptr;
        Float4 u{}, v{}, w{};   // homogeneous world position -> projective texture coordinates (u/w, v/w)
    };

    // An actor that places remembered meshes (DrawPacket::actor), as it stands this frame
    struct ActorPose
    {
        const void* actor = nullptr;
        Float4x4    pose{};   // rows: its axes, then its Location
    };

    struct Frame
    {
        uint64_t index = 0;
        Camera   camera;
        std::vector<DrawPacket> draws;
        std::vector<Light>      lights;
        std::vector<SpotCookie> cookies;
        Float3      ambient{ 0, 0, 0 };
        Environment env;
        bool        levelChanged = false;
        uint32_t    survey = 0;   // the number of surveys of the level so far (pt_capture.cpp Survey)
        std::vector<ActorPose> actorPoses;
    };

    // Capture side. Called from the game's render thread (the only thread that renders).
    namespace Capture
    {
        void BeginFrame();
        void EndFrame();
        void SetCamera(const Camera& camera);
        void AddDraw(const DrawPacket& draw);
        void ReplaceDraw(size_t index, const DrawPacket& draw);
        // A draw kept for the next frame (glass, water, the sky zone as this frame drew them): its resources are held
        // until ReleaseCarried, after that frame has added it (AddDraw holds them from there) or dropped it. The game
        // may free a texture in between: the next frame's AddDraw took a reference on a freed cube map (03_bank)
        void Carry(const DrawPacket& draw);
        void ReleaseCarried();
        void SetLights(std::vector<Light>&& lights, Float3 ambient, const Environment& env = {});
        void SetActorPoses(std::vector<ActorPose>&& poses);
        // Records a projected spot light the game drew with, once per light and frame
        void AddCookie(const SpotCookie& cookie);
        // A survey of the whole level was added to this frame's draws; it counts them
        void SetSurvey(uint32_t survey);
        // A piece of the level the remake hides (scene.json hide rules, pt_backend_scene.cpp HideByRemakeRule), by the
        // origin of its transform and its triangle count: the game draws it neither (its depth prepass too), so its
        // depth does not stand in front of the remake's meshes behind it and fail the composite there (a sea tunnel
        // through a hidden rock showed black). Still captured, as a stand-in is. Cleared with the level
        void HideGameDraw(const Float3& anchor, uint32_t primitives);
        void ClearHiddenGameDraws();
        void LevelChanged();
        void OnDeviceReset();
        // The game draws water, glass and reflective materials over the traced image instead of the tracer
        bool GameDrawsTranslucency();
        // The sky zone is the level's (PathTracingDev.LevelSky, on): its camera and meshes as the game last drew them
        // in the level, in every frame, whether or not the game draws the zone in this one. Off: only the frames that draw it
        bool LevelSky();
        const Frame& Current();
        // The F9 editor's click (pt_emit_editor.cpp): the game's effect draws (its glow, particle and unlit materials:
        // light beams, halo cards, mist, sparks; drawn, or hidden for the fog) whose triangles cover a point of the
        // view. Found on the CPU from their vertices as the game draws the frame after the request, one entry a
        // material, the nearest first
        struct EffectHit
        {
            std::string material;
            Float3      at{};          // where the view's ray meets it
            float       depth = 0.0f;  // along the view
        };
        void RequestEffectPick(float x, float y);        // fractions of the view, from its top left
        bool EffectPick(std::vector<EffectHit>& hits);   // false until that frame was drawn
    }

    namespace Lights
    {
        void Collect(const Camera& camera);
        // The actor of the level that places a mesh drawn with this transform: its Location is the transform's origin and
        // its Rotation the transform's axes. search: look through the level's actors (once a while per mesh); otherwise
        // only the actors already found. Its pose then is in pose; from then on Collect reports where it stands each frame.
        const void* ActorOf(const Float4x4& localToWorld, bool search, Float4x4& pose);
        // Emissive lighting (PathTracing.LightingMode, off by default, with the traced light level): glowing
        // surfaces light the scene in place of the game's placed lights and its ambient (pt_emitters.hlsl). Fixed for the
        // session, as the traced light level is.
        bool EmissiveLighting();
        // Particles light with it too (PathTracing.EmissiveParticles, off by default): otherwise a particle is
        // drawn as without the emissive lighting
        bool EmissiveParticles();
        // Glows with no surface of their own (bRenderBase off: light beams, halo cards) light with it too
        // (PathTracing.EmissiveGlowCards, off by default): otherwise drawn as without the emissive lighting
        bool EmissiveGlowCards();
        // A sheet the game draws with its glass shaders but no environment pass (a paper note, a label) is a lit surface
        // with it (PathTracing.EmissiveLitSheets, on by default; pt_backend_scene.cpp WriteInstance): as a glass
        // layer only the lamps' direct light reaches it
        bool EmissiveSheets();
        // The glowing surfaces are lights of the light list, as the level's placed lights are in the game's lighting
        // (PathTracing.EmissiveLightList, on by default): lit, shadowed and bounced by the same code. 0: each
        // pixel picks points on them instead (pt_direct.hlsl EmitPickCS), the lighting as it was before
        bool EmissiveSurfaceLights();
        // Test (PathTracingDev.LogEmissiveLamps): the lamps nearest the camera go to the log
        bool EmissiveLog();
        // How much of its light a lamp's glowing mesh sends now, by the actor that places it (ActorOf), read from the
        // game each frame, in view or not: 0 while it is hidden, switched off or shot out (EGameplayObjectLight), its
        // flicker while it malfunctions, 1 otherwise
        float FixtureLevel(const void* actor);
        // A spot that a fixture which turns by itself carries (a beacon turning its lamp, the lighthouse's): where it
        // points now and how wide its cone is, as the game turns it with the fixture. Nothing else of the game's light
        // is read: where the light comes from, its colour and its strength are the fixture's glowing surface's.
        struct FixtureBeam
        {
            Float3 direction{};
            float  cosInner = 1.0f, cosOuter = 0.0f;
        };
        // The beams of the fixture this actor is, among the game's lights of the frame (placed); none for a fixture that
        // does not turn or carries no spot
        std::vector<FixtureBeam> FixtureBeams(const void* actor, const std::vector<Light>& placed);
        // An actor's name (EGameplayObjectLight11), empty when it has none to read
        std::string ActorName(const void* actor);
        // The level's particle systems that run now, read from the game each frame, in view or not (the game draws a
        // system only while it is in view): each Engine.Emitter actor's systems that the game has not disabled, of
        // emitters it has neither deleted nor hidden and whose spawner (their Owner: a candle) is not put out. The
        // emissive lighting keeps a system's light by them while the game does not draw it
        struct ParticleSystem
        {
            const void* emitter = nullptr;   // the actor
            std::string material;            // what its particles are drawn with, by name; empty when not read
            Float3      at{};                // where the actor stands
            float       level = 1.0f;        // its spawner's (FixtureLevel)
            bool        steady = true;       // it makes a new particle for each dead one (a flame; not a burst of sparks)
        };
        const std::vector<ParticleSystem>& ParticleSystems();
        // The level's flashlights (Echelon.EFlashLight: the one a guard holds, or one lying where it was dropped), read
        // from the game each frame, in view or not: where its lens is and points, and whether it shines. The emissive
        // lighting's light of it comes from the lens (pt_backend_scene.cpp SurfaceLights), not from the light actor the
        // game hangs on it.
        struct Flashlight
        {
            const void* actor = nullptr;
            Float3      lens{}, direction{};
            bool        on = false;
            // A thrown flare (EFlare): its burning end, lit all round while the game has it burning
            bool        flare = false;
        };
        const std::vector<Flashlight>& Flashlights();
        // Takes Sam to a place in the level (target, seen from the camera at eye: he stops short of it), flying: the game's ghost cheat (through walls, no falling; the movement keys
        // and the mouse fly him, the camera stays behind him as ever) and the engine's SetLocation. FlyBack puts him
        // back where he stood and on his feet (walk). The game's FreeCam cheat (EPlayerCam.m_freeCam) does nothing in
        // the game as shipped. False where the game's player was not found or the game refused.
        bool FlyTo(const Float3& target, const Float3& eye);
        bool FlyBack();
        bool FlyingOn();
        // The game's PlayersOnly cheat, switched: everything but the player stands still
        bool FreezeLevel();
        // A test's hand on a lamp (PathTracingDev.EmissiveEditorTest 5): calls a script function without arguments on the actor of
        // that name that places a glowing mesh (TurnOff); false where the actor or the function is not found
        bool TestCallFixture(const std::string& name, const wchar_t* function);
        // The level's sky zones: each SkyZoneInfo's zone (as MeshZones gives it for the meshes in it) and where it stands,
        // which is where the game draws that sky zone from
        struct SkyZone
        {
            const void* zone = nullptr;
            Float3      at{};
        };
        std::vector<SkyZone> SkyZones();
        // The level's ZoneInfo actors (SkyZoneInfos among them, not the LevelInfo), each with the number of the BSP zone it
        // stands in, which is the zone it is the actor of
        struct ZoneActor
        {
            const void* actor = nullptr;
            int         number = 0;
            bool        interior = false;   // InteriorZone
            Float3      at{};               // where it stands
        };
        std::vector<ZoneActor> ZoneActors();
        // The level's LevelInfo: the actor of every zone without a ZoneInfo of its own (null before the level is read)
        const void* LevelInfo();
    }

    // Backend side
    namespace Backend
    {
        bool Ready();
        // PathTracingDev.RasterThroughSidecar (read at startup): nothing traced; the game draws its own image, which goes
        // through the 64-bit reconstructor (its upscaler at native resolution: FSR's anti-aliasing) and back (raster_input.hlsl)
        bool RasterThroughSidecar();
        // PathTracing.WholeLevel (read at startup; docs/PathTracing_Fog_Zones_Plan.md topic 4): every remembered mesh of
        // the zones joined by portals traced for the camera, the level's stand-ins never (nor drawn by the game)
        bool WholeLevel();
        void OnLevelChanged();
        void OnDynamicDraw(IDirect3DDevice9* device, const DrawPacket& draw, uint32_t drawIndex, uint64_t frameIndexOverride = UINT64_MAX);
        // raster: SCCT's own surface layers (pt::Raster); a null layer leaves the traced surface data
        bool RenderAndComposite(IDirect3DDevice9* device, const Frame& frame, IDirect3DSurface9* target, bool useSceneDepth = true,
            const Raster::Layers& raster = {});
        // Writes the finished main view next to the dump of the frame's composite, if there was one
        void DumpFinal(IDirect3DDevice9* device, IDirect3DSurface9* target);
        // After the game has drawn its sky zone over the composite: lays the frame's traced glass and water that stand in
        // front of the sky over it again, blended over the game's sky (composite.hlsl, TransferGlassOverSky)
        void CompositeGlassOverSky(IDirect3DDevice9* device, const Frame& frame, IDirect3DSurface9* target);
        void OnDeviceReset();
        void OnDeviceRelease();
        // The level's first virtual geometry bake (pt_vg.hpp) is running: the game waits behind a progress screen
        bool VirtualGeometryHolding(float& progress, std::string& status);
        // The emissive lighting's lamps of the last frame built (the glowing meshes that send light, or would with
        // another value: pt_backend_scene.cpp SurfaceLights), for the editor (pt_emit_editor.cpp) and the log
        struct EmitLamp
        {
            std::string material;
            std::string lamp;          // the name its own entry goes by (Emit.<Material>@<Lamp>)
            Float3      position{};    // where its light comes from (its strongest part)
            float       strength = 0;  // what it sends: its entry's, or what it gets without one
            float       fallback = 0;  // what it gets without an entry
            float       level = 1;     // its lamp's state now: 0 switched off or shot out .. 1 lit
            float       size = 0;      // its glowing surface's light (luminance times area), the most of its parts
            float       beam = 0;      // degrees across, 0: none
            float       fog = 1;       // how much it lights the volumetric fog (its entry's "fog", 1 without)
            std::string parts;         // PathTracingDev.LogEmissiveLamps: its first lights, each where it stands and what it sends
            float       source = 0;    // its strongest light's radius as its shadows see it (units)
            Float3      colour{};      // its light's colour (luminance 1): its entry's, or its surface's made paler
            Float3      surface{};     // its surface's colour (luminance 1)
            bool        own = false;       // it has an entry of its own (material@lamp)
            bool        given = false;     // its material has an entry
            bool        silenced = false;  // its entry says off
            bool        particle = false;
            bool        unlit = false;     // an unlit surface without a glow material
            bool        passing = false;   // rebuilt every frame (a particle system, a skinned mesh): no lamp of its own
            bool        named = false;     // a lamp by its entry: one light in the middle of its mesh
            bool        inside = false;    // ...which its mesh shadows (the entry's "inside")
            uint32_t    lights = 0;        // the lights it makes
        };
        const std::vector<EmitLamp>& EmitLamps();
        // Work the level still needs after a load (relief maps, loose sets, the virtual geometry's bake and the sections
        // in view): true while some is outstanding, with its progress 0..1 and what it is
        bool Preparing(float& progress, std::string& status);
    }
}
