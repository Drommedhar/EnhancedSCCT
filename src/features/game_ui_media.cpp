#include "stdafx.h"
#include "vendor/enhanced_engine/gamelink/producer.hpp"
#include <wincodec.h>
#include <wrl/client.h>
#include <array>
#include "game_ui_pad.hpp"
#include "bink_lock.hpp"
#include "video_skip.hpp"
#include <thread>

#pragma comment(lib, "windowscodecs.lib")

namespace GameUI
{
    using Microsoft::WRL::ComPtr;
    using ee::gameui::Producer;
    using ee::sim::ensure;

    // The UMD footer points to a table of NUL-terminated virtual filenames
    // followed by the file offset, size and flags.
    class Archive
    {
        std::ifstream file{"dynamic-pc.umd", std::ios::binary};
        std::string table;
        uint32_t start = 0;
    public:
        Archive()
        {
            uint32_t footer[5]{};
            file.seekg(-20, std::ios::end);
            file.read(reinterpret_cast<char*>(footer), sizeof footer);
            start = footer[1];
            if (!file || footer[0] != 0x9fe3c5a3 || footer[2] <= start || footer[2] - start > 16u << 20)
                return;
            table.resize(footer[2] - start);
            file.seekg(start);
            if (!file.read(table.data(), table.size()))
                table.clear();
        }

        bool Send(Producer& game, uint64_t id, IWICImagingFactory* factory, const std::string& texture, unsigned kind, unsigned index)
        {
            const auto key = "Data\\Magma\\DataPC\\Textures\\" + texture + ".dds" + '\0';
            auto match = table.find(key);
            if (match == table.npos || match + key.size() + 8 > table.size())
                return false;
            uint32_t entry[2];
            std::memcpy(entry, table.data() + match + key.size(), sizeof entry);
            if (entry[0] >= start || !entry[1] || entry[1] > start - entry[0] || entry[1] > (2u << 20))
                return false;
            std::vector<BYTE> bytes(entry[1]);
            file.seekg(entry[0]);
            if (!file.read(reinterpret_cast<char*>(bytes.data()), bytes.size()))
                return false;

            ComPtr<IWICStream> stream;
            ComPtr<IWICBitmapDecoder> decoder;
            ComPtr<IWICBitmapFrameDecode> frame;
            ComPtr<IWICBitmapSource> source;
            UINT w = 0, h = 0;
            if (FAILED(factory->CreateStream(&stream)) || FAILED(stream->InitializeFromMemory(bytes.data(), entry[1])) ||
                FAILED(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &decoder)) ||
                FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&w, &h)) || !w || !h || uint64_t(w)*h > 640*480 ||
                FAILED(WICConvertBitmapSource(GUID_WICPixelFormat32bppBGRA, frame.Get(), &source)))
                return false;
            std::vector<BYTE> pixels(w*h*4);
            return SUCCEEDED(source->CopyPixels(nullptr, w*4, pixels.size(), pixels.data())) &&
                game.image(id, kind, index, {w, h, w*4, pixels.data()});
        }
    };

    struct Movie
    {
        uint32_t width, height, frames, current, last, rate, divisor;
    };

    template<class T> T Bink(const char* exportName)
    {
        auto proc = GetProcAddress(GetModuleHandleW(L"binkw32.dll"), exportName);
        ensure(proc != nullptr, "Unavailable Bink function");
        return reinterpret_cast<T>(proc);
    }

    void Video(Producer& game, uint64_t id, const std::string& map)
    {
        auto open = Bink<Movie*(__stdcall*)(const char*, unsigned)>("_BinkOpen@8");
        auto close = Bink<void(__stdcall*)(Movie*)>("_BinkClose@4");
        auto decode = Bink<int(__stdcall*)(Movie*)>("_BinkDoFrame@4");
        auto advance = Bink<void(__stdcall*)(Movie*)>("_BinkNextFrame@4");
        auto wait = Bink<int(__stdcall*)(Movie*)>("_BinkWait@4");
        auto pause = Bink<int(__stdcall*)(Movie*, int)>("_BinkPause@8");
        auto copy = Bink<int(__stdcall*)(Movie*, void*, int, unsigned, unsigned, unsigned, unsigned)>("_BinkCopyToBuffer@28");
        auto path = "..\\Data\\Videos\\" + map + "_intro.bik";
        auto tracks = Bink<void(__stdcall*)(unsigned, unsigned*)>("_BinkSetSoundTrack@8");
        auto volume = Bink<void(__stdcall*)(Movie*, unsigned, int)>("_BinkSetVolume@12");
        unsigned track = 0;
        // The game already played this intro full screen (watched or skipped with Esc): the panel shows a still of it,
        // opened without a sound track, never a second playback.
        const bool still = VideoSkip_IntroShown(map);
        // The video's audio ends with the video: silenced first, then closed, so a skip never leaves its sound playing
        auto release = [&](Movie* m)
        {
            std::lock_guard bink(BinkApiLock());
            if (!m) return;
            volume(m, track, 0);
            pause(m, 1);
            close(m);
        };
        std::unique_ptr<Movie, decltype(release)> movie(nullptr, release);
        {
            std::lock_guard bink(BinkApiLock());
            tracks(still ? 0 : 1, &track);
            movie.reset(open(path.c_str(), 0x4000));
            ensure(movie && movie->rate && movie->divisor && movie->width && movie->height && uint64_t(movie->width)*movie->height <= 640*480, "No supported intro video");
            volume(movie.get(), track, still ? 0 : 0x4000);
            if (still) pause(movie.get(), 1);
        }
        auto w = movie->width, h = movie->height;
        std::vector<uint32_t> pixels(w*h);
        if (game.activeLoad() != id) return;
        game.video(id, 1, EE_UI_VIDEO_OPEN, {w, h, movie->frames, movie->rate, movie->divisor});
        // The native intro precedes LoadMap. Skip its black lead-in on the Lighthouse replay and for the still.
        if ((still || map == "01_lighthouse") && movie->divisor && movie->rate)
        {
            auto seek = Bink<void(__stdcall*)(Movie*, unsigned, unsigned)>("_BinkGoto@12");
            auto scene = 1 + 2ull * movie->rate / movie->divisor;
            std::lock_guard bink(BinkApiLock());
            if (scene < movie->frames) seek(movie.get(), unsigned(scene), 0);
        }
        if (still)
        {
            {
                std::lock_guard bink(BinkApiLock());
                decode(movie.get());
                copy(movie.get(), pixels.data(), w*4, h, 0, 0, 3);
            }
            if (game.activeLoad() == id) game.videoFrame(id, 1, movie->current, {w, h, w*4, pixels.data(), EE_UI_BGRX8});
            spdlog::info("GameUI: intro already shown, briefing panel keeps a still of frame {} without sound", movie->current);
            movie.reset();
            if (game.activeLoad() == id) game.video(id, 1, EE_UI_VIDEO_ENDED);
            return;
        }
        bool paused = false;
        auto initial = movie->current;
        auto clock = ee::sim::qpc();
        while (game.activeLoad() == id && game.linked())
        {
            auto cmd = game.videoCommand();
            if (cmd == EE_UI_VIDEO_STOP) break;
            std::unique_lock bink(BinkApiLock());
            if ((cmd == EE_UI_VIDEO_PAUSE) != paused)
            {
                paused = !paused;
                pause(movie.get(), paused);
                spdlog::info("GameUI: Bink paused {} at {} frame {}", paused, GetTickCount64(), movie->current);
            }
            if (paused || wait(movie.get()))
            {
                bink.unlock();
                Sleep(1);
                continue;
            }
            decode(movie.get());
            constexpr unsigned Surface32 = 3;
            copy(movie.get(), pixels.data(), w*4, h, 0, 0, Surface32);
            auto current = movie->current;
            auto frames = movie->frames;
            if (current < frames) advance(movie.get());
            bink.unlock();
            if (game.activeLoad() != id || !game.videoFrame(id, 1, current, {w, h, w*4, pixels.data(), EE_UI_BGRX8})) break;
            if (current == initial || (current - initial) % 30 == 0)
                spdlog::info("GameUI: Bink track {} frame {} media {} ms elapsed {} ms", track, current,
                    (current - initial) * 1000. * movie->divisor / movie->rate, ee::sim::elapsedMs(clock));
            if (current >= frames) break;
        }
        spdlog::info("GameUI: Bink video stopped, audio released at {}", GetTickCount64());
        movie.reset();
        if (game.activeLoad() == id) game.video(id, 1, EE_UI_VIDEO_ENDED);
    }

    void Pad(Producer& game, uint64_t id)
    {
        PadEdges edges;
        while (game.activeLoad() == id && game.linked())
        {
            if (SDL_WasInit(SDL_INIT_GAMEPAD) && game.presenting())
            {
                SDL_UpdateGamepads();
                int count = 0;
                auto ids = SDL_GetGamepads(&count);
                SDL_LockJoysticks();
                SDL_Gamepad* pad = nullptr;
                for (int i = 0; !pad && i < count; ++i) pad = SDL_GetGamepadFromID(ids[i]);
                edges.sample(pad, [&](unsigned button){ game.input(button, EE_UI_INPUT_PRESS); });
                SDL_UnlockJoysticks();
                SDL_free(ids);
            }
            Sleep(12);
        }
    }

    void Media(Producer& game, uint64_t id, std::string map, std::string icon, std::vector<std::string> people)
    {
        static std::mutex decoder;
        std::lock_guard lock(decoder);
        if (game.activeLoad() != id) return;
        auto com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        std::thread(Pad, std::ref(game), id).detach();
        try
        {
            Archive archive;
            ComPtr<IWICImagingFactory> factory;
            if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))))
            {
                unsigned images = archive.Send(game, id, factory.Get(), "Maps\\" + icon, EE_UI_IMAGE_MAP, 0);
                for (unsigned i = 0; i < people.size() && game.activeLoad() == id; ++i)
                    images += archive.Send(game, id, factory.Get(), "NewGame\\" + people[i], EE_UI_IMAGE_PERSON, i);
                spdlog::info("GameUI: {} images", images);
            }
            while (game.activeLoad() == id && game.linked() && !game.presenting()) Sleep(4);
            if (game.activeLoad() == id && game.presenting()) Video(game, id, map);
        }
        catch (const std::exception& e)
        {
            spdlog::warn("GameUI: {}", e.what());
            if (game.activeLoad() == id) game.video(id, 1, EE_UI_VIDEO_FAILED);
        }
        if (SUCCEEDED(com)) CoUninitialize();
    }
}
