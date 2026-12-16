#pragma once
#include "ee_gameui_protocol.h"
#include <cstddef>
#include <cstdint>
#include <iterator>

namespace ee::gameui::graphics {
enum Key : uint32_t {
    Mode,
    Resolution,
    FPSLimit,
    UseVSync,
    Brightness,
    Contrast,
    ShaderModel,
    Anisotropy,
    Trilinear,
    HiResTextures,
    Specular,
    ParallaxMapping,
    RasterHDR,
    ToneMapping,
    AntiAliasing,
    SMAA,
    ShadowQuality,
    UseHWShadowMapping,
    HQSoftShadows,
    TurnOffDistanceScale,
    PathTracing,
    Upscaler,
    UpscalerQuality,
    Denoiser,
    Sharpening,
    Bounces,
    SamplesPerPixel,
    LightingMode,
    TracedLightLevel,
    Exposure,
    VolumetricFog,
    Relief,
    ReliefStepPixels,
    ReliefTrianglePixels,
    HDR,
    HDRPeakNits,
    HDRPaperWhiteNits,
    HDRInterfaceNits,
    HDRHighlights,
    Count
};
enum Timing { Live, Restart };
struct Option {
    Key key;
    unsigned group;
    const char* id;
    const char* label;
    const char* choices;
    int first,last,step;
    Timing timing;
    const char* description;
};
inline constexpr const char* groups[]={"Display","Textures and effects","Shadows and edges","Reconstruction","Traced lighting","HDR output"};
inline constexpr Option options[]={
    {Mode,0,"Mode","Display mode","Fullscreen,Borderless,Windowed",0,2,1,Live,
        "Changes how the game window occupies the screen."},
    {Resolution,0,"Resolution","Resolution","",0,0,1,Live,
        "Changes the game resolution. Borderless mode always follows the monitor."},
    {FPSLimit,0,"FPSLimit","Frame limit","30,40,50,60,75,90,100,120,144,165,180,200,240,300,360,Refresh,Uncapped",0,16,1,Live,
        "Caps frames per second. Refresh follows the current display."},
    {UseVSync,0,"UseVSync","Vertical sync","Off,On",0,1,1,Restart,
        "Synchronizes presentation to display refresh in exclusive fullscreen."},
    {Brightness,0,"Brightness","Brightness","",0,100,5,Live,
        "Changes the brightness of the game image."},
    {Contrast,0,"Contrast","Contrast","",0,100,5,Live,
        "Adjusts the separation between dark and bright areas."},
    {ShaderModel,1,"ShaderModel","Shader model","1.1,3.0",0,1,1,Restart,
        "Chooses the legacy or high dynamic range shader path."},
    {Anisotropy,1,"Anisotropy","Texture filtering","Off,2x,4x,8x,16x",0,4,1,Restart,
        "Preserves texture detail on surfaces viewed at an angle."},
    {Trilinear,1,"Trilinear","Trilinear filtering","Off,On",0,1,1,Restart,
        "Blends neighboring texture detail levels as the camera moves."},
    {HiResTextures,1,"HiResTextures","High resolution textures","Off,On",0,1,1,Restart,
        "Loads higher resolution texture levels when available."},
    {Specular,1,"Specular","Specular highlights","Off,On",0,1,1,Restart,
        "Draws highlights from light reflected by surfaces."},
    {ParallaxMapping,1,"ParallaxMapping","Parallax mapping","Off,On",0,1,1,Restart,
        "Offsets texture samples to suggest depth on textured surfaces."},
    {RasterHDR,1,"RasterHDR","HDR rendering","Off,On",0,1,1,Restart,
        "Preserves bright lighting in the original renderer before tone mapping."},
    {ToneMapping,1,"ToneMapping","Tone mapping","Off,On",0,1,1,Restart,
        "Maps the lighting range into the visible display range."},
    {AntiAliasing,2,"AntiAliasing","Multisampling","Off,2x,4x,8x",0,3,1,Restart,
        "Samples geometry edges more than once in the original renderer."},
    {SMAA,2,"SMAA","SMAA","Off,On",0,1,1,Live,
        "Smooths visible edges after the original renderer finishes a frame."},
    {ShadowQuality,2,"ShadowQuality","Shadow resolution","Low,Medium,High,Very high,Ultra,Maximum",0,5,1,Restart,
        "Controls the resolution of shadow maps. Larger maps need more memory."},
    {UseHWShadowMapping,2,"UseHWShadowMapping","Hardware shadows","Off,On",0,1,1,Restart,
        "Uses hardware shadow mapping in the original renderer."},
    {HQSoftShadows,2,"HQSoftShadows","Soft shadows","Off,On",0,1,1,Restart,
        "Uses higher quality filtering on shadow edges."},
    {TurnOffDistanceScale,2,"TurnOffDistanceScale","Shadow distance","1x,2x,4x,8x",0,3,1,Live,
        "Keeps lights and shadows visible farther from the camera."},
    {PathTracing,3,"PathTracing","Path tracing","Off,On",0,1,1,Restart,
        "Selects the path tracer for the next launch. Additional renderer files may be required."},
    {Upscaler,3,"Upscaler","Upscaler","Auto,FSR,DLSS",0,2,1,Live,
        "Selects a supported reconstruction backend for traced frames."},
    {UpscalerQuality,3,"UpscalerQuality","Render quality","Native,Quality,Balanced,Performance,Ultra performance",0,4,1,Live,
        "Controls internal resolution before reconstruction."},
    {Denoiser,3,"Denoiser","Denoiser","Off,On",0,1,1,Live,
        "Reconstructs noisy traced samples using the active backend."},
    {Sharpening,3,"Sharpening","Sharpening","",0,100,5,Live,
        "Adds local contrast after image reconstruction."},
    {Bounces,4,"Bounces","Ray bounces","",1,4,1,Live,
        "Limits how many times a path can reflect light."},
    {SamplesPerPixel,4,"SamplesPerPixel","Samples per pixel","",1,8,1,Live,
        "Traces additional samples for each pixel to reduce noise."},
    {LightingMode,4,"LightingMode","Lighting","Placed,Emissive",0,1,1,Restart,
        "Chooses placed lights or light from emissive surfaces."},
    {TracedLightLevel,4,"TracedLightLevel","Traced light meter","Off,On",0,1,1,Restart,
        "Lets the mod use its traced illumination sample for the light meter."},
    {Exposure,4,"Exposure","Exposure","",25,200,5,Live,
        "Scales the brightness of traced lighting."},
    {VolumetricFog,4,"VolumetricFog","Volumetric fog","Off,On",0,1,1,Live,
        "Shows light scattered through fog in the traced scene."},
    {Relief,4,"Relief","Surface relief","Off,Boxes,Triangles",0,2,1,Restart,
        "Adds surface detail. Triangles failed on the reference PC at the default 8M budget."},
    {ReliefStepPixels,4,"ReliefStepPixels","Relief step","",50,400,25,Live,
        "Sets the pixel spacing for box relief. Smaller steps show finer detail."},
    {ReliefTrianglePixels,4,"ReliefTrianglePixels","Triangle size","",100,800,50,Live,
        "Sets triangle size in pixels. The reference test failed at the default 8M budget."},
    {HDR,5,"HDR","HDR10 output","Off,On",0,1,1,Live,
        "Outputs HDR10 on a compatible display with Windows HDR enabled."},
    {HDRPeakNits,5,"HDRPeakNits","Peak luminance","",0,17,1,Live,
        "Sets the brightest output level. Auto reads the display limit."},
    {HDRPaperWhiteNits,5,"HDRPaperWhiteNits","Paper white","",0,33,1,Live,
        "Controls the luminance of normal white surfaces."},
    {HDRInterfaceNits,5,"HDRInterfaceNits","Interface white","",0,33,1,Live,
        "Controls the brightness of the game interface in HDR."},
    {HDRHighlights,5,"HDRHighlights","Highlight recovery","",0,200,5,Live,
        "Restores bright image detail during HDR output."},
};
constexpr bool valid(){
    if(std::size(options)!=Count || Count>64) return false;
    for(unsigned i=0;i<Count;++i){
        auto& row=options[i];
        if(row.key!=i || row.group>=std::size(groups) || row.first>row.last || !*row.description) return false;
        if(i && (row.group<options[i-1].group || row.group>options[i-1].group+1)) return false;
    }
    return true;
}
static_assert(valid());
struct State {
    uint64_t disabled;
    int32_t values[Count];
    uint32_t selected,width,height,error,shadowWidth;
};
static_assert(sizeof(State)==184);
// Graphics can append this while waiting for a response. The base settings record stays the same size.
struct TracingModal {
    uint32_t focused;
    char title[32], body[196], yes[16], no[16];
};
static_assert(sizeof(State)+sizeof(TracingModal)<=EE_UI_TEXT_CHUNK);
inline constexpr int tracingModalBottom=700;
inline constexpr int tracingOptionLeft=281,tracingOptionRight=719,tracingOptionHeight=49;
constexpr int tracingOptionTop(int index){ return tracingModalBottom-124+index*56; }
constexpr int tracingOptionAt(int x,int y){
    if(x<tracingOptionLeft || x>=tracingOptionRight) return -1;
    for(int i=0;i<2;++i)
        if(y>=tracingOptionTop(i) && y<tracingOptionTop(i)+tracingOptionHeight) return i;
    return -1;
}

// The path tracing prompts the Graphics page opens in the TracingModal. Switching PATH TRACING on asks for the
// work-in-progress notice once (the mod's PathTracing.NoticeAccepted), then for consent to download the GPU vendor's
// upscaler files when they are missing, shows the download's progress, and asks to restart: the renderer is chosen when
// the game starts, so a change that the running renderer does not reflect also asks to restart. A failed download asks
// to try again. Opening the page with PATH TRACING on and the files missing offers the download once per session.
enum class TracingFiles : uint32_t { Missing, Present, Downloading, Failed, Done };   // the mod's PtFilesState
enum class TracingPrompt : uint32_t { None, Notice, Download, Downloading, Failed, Restart };
enum class TracingAction : uint32_t { None, AcceptNotice, StartDownload, Restart };
struct TracingFacts {
    bool requested;   // PATH TRACING as saved
    bool running;     // the renderer this session started with
    TracingFiles files;
};
constexpr bool tracingFilesNeeded(TracingFiles files){
    return files==TracingFiles::Missing || files==TracingFiles::Failed;
}
// The prompt after PATH TRACING was saved (the notice already accepted when it was switched on)
constexpr TracingPrompt tracingAfterSave(const TracingFacts& f){
    if(f.requested && tracingFilesNeeded(f.files)) return TracingPrompt::Download;
    if(f.requested && f.files==TracingFiles::Downloading) return TracingPrompt::Downloading;
    if(f.requested!=f.running || (f.requested && f.files==TracingFiles::Done)) return TracingPrompt::Restart;
    return TracingPrompt::None;
}
// Answers: Downloading has one option (index 0, the prompt closes and the download goes on), the others two (0 YES)
constexpr int tracingOptions(TracingPrompt prompt){
    return prompt==TracingPrompt::None?0:prompt==TracingPrompt::Downloading?1:2;
}
struct TracingFlow {
    TracingPrompt open=TracingPrompt::None;
    bool watching=false;   // a download started here: its end asks to restart or to try again
    bool offered=false;    // the missing files were offered this session
    // PATH TRACING switched: on without the notice accepted asks for it first and saves nothing yet
    constexpr bool toggle(bool on,bool noticeAccepted){
        if(on && !noticeAccepted){ open=TracingPrompt::Notice; return false; }
        return true;
    }
    constexpr void saved(const TracingFacts& f){
        open=tracingAfterSave(f);
        if(open==TracingPrompt::Download) offered=true;
        if(open==TracingPrompt::Downloading) watching=true;
    }
    // The page was opened (or the presenter came back to it)
    constexpr void opened(const TracingFacts& f){
        if(open==TracingPrompt::None && f.requested && tracingFilesNeeded(f.files) && !offered){
            open=TracingPrompt::Download;
            offered=true;
        }
    }
    // Every frame of the page: a watched download's end opens its prompt while PATH TRACING is still on
    constexpr void tick(const TracingFacts& f){
        if(!watching || (f.files!=TracingFiles::Done && f.files!=TracingFiles::Failed)) return;
        watching=false;
        if(!f.requested) return;
        open=f.files==TracingFiles::Done?TracingPrompt::Restart:TracingPrompt::Failed;
    }
    constexpr TracingAction answer(bool yes){
        auto was=open;
        open=TracingPrompt::None;
        if(!yes || was==TracingPrompt::Downloading) return TracingAction::None;
        switch(was){
        case TracingPrompt::Notice: return TracingAction::AcceptNotice;
        case TracingPrompt::Download:
        case TracingPrompt::Failed:
            open=TracingPrompt::Downloading;
            watching=true;
            return TracingAction::StartDownload;
        case TracingPrompt::Restart: return TracingAction::Restart;
        default: return TracingAction::None;
        }
    }
};

// Set in State::disabled above the keys while the game shows the live world right of the panel (paused mission).
inline constexpr uint64_t worldPreview=uint64_t(1)<<63;
inline constexpr int panelWidth=428,tabTop=68,tabBottom=119,groupTop=132,groupBottom=191,listTop=209,rowHeight=49;
constexpr unsigned firstRow(unsigned group){
    for(unsigned i=0;i<Count;++i) if(options[i].group==group) return i;
    return 0;
}
constexpr unsigned adjacentGroup(unsigned selected,int step){
    auto group=int(options[selected].group);
    auto count=int(std::size(groups));
    return firstRow((group+step+count)%count);
}
constexpr int advance(const Option& row,int current,int direction){
    int next=current+direction*row.step;
    if(next<row.first) return *row.choices?row.last:row.first;
    if(next>row.last) return *row.choices?row.first:row.last;
    return next;
}
constexpr void availability(State& state,bool tracing,bool forced,unsigned runningRelief){
    state.disabled=0;
    auto disable=[&](Key key){state.disabled|=uint64_t(1)<<key;};
    auto& v=state.values;
    if(v[Mode]==EE_UI_DISPLAY_BORDERLESS) disable(Resolution);
    if(v[Mode]!=EE_UI_DISPLAY_FULLSCREEN) disable(UseVSync);
    if(tracing){
        disable(SMAA);
        disable(TurnOffDistanceScale);
        if(forced)
            for(auto& row:options)
                if(row.key>=ShaderModel && row.key<PathTracing && row.key!=Anisotropy) disable(row.key);
    }
    if(!v[PathTracing] || !tracing)
        for(auto& row:options) if(row.key>PathTracing) disable(row.key);
    if(v[LightingMode]){
        v[TracedLightLevel]=1;
        disable(TracedLightLevel);
    }
    if(v[Relief]!=1 || runningRelief!=1) disable(ReliefStepPixels);
    if(v[Relief]!=2 || runningRelief!=2) disable(ReliefTrianglePixels);
    if(!v[HDR])
        for(auto& row:options) if(row.key>HDR) disable(row.key);
}
constexpr bool active(const State& state,Key key){
    return !(state.disabled&(uint64_t(1)<<key));
}
}

