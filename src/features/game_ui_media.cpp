#include "stdafx.h"
#include "vendor/enhanced_engine/gamelink/producer.hpp"
#include <wincodec.h>
#include <wrl/client.h>
#include <array>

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
        std::unique_ptr<Movie, decltype(close)> movie(open(path.c_str(), 0), close);
        ensure(movie && movie->width && movie->height && uint64_t(movie->width)*movie->height <= 640*480, "No supported intro video");
        auto w = movie->width, h = movie->height;
        std::vector<uint32_t> pixels(w*h);
        if (game.activeLoad() != id) return;
        game.video(id, 1, EE_UI_VIDEO_OPEN, {w, h, movie->frames, movie->rate, movie->divisor});
        // The native intro precedes LoadMap. Skip its black lead-in on the Lighthouse replay.
        if (map == "01_lighthouse" && movie->divisor && movie->rate)
        {
            auto seek = Bink<void(__stdcall*)(Movie*, unsigned, unsigned)>("_BinkGoto@12");
            auto scene = 1 + 2ull * movie->rate / movie->divisor;
            if (scene < movie->frames) seek(movie.get(), unsigned(scene), 0);
        }
        bool paused = false;
        while (game.activeLoad() == id && game.linked())
        {
            auto cmd = game.videoCommand();
            if (cmd == EE_UI_VIDEO_STOP) break;
            if ((cmd == EE_UI_VIDEO_PAUSE) != paused)
            {
                paused = !paused;
                pause(movie.get(), paused);
            }
            if (paused || wait(movie.get()))
            {
                Sleep(4);
                continue;
            }
            decode(movie.get());
            constexpr unsigned Surface32 = 3;
            copy(movie.get(), pixels.data(), w*4, h, 0, 0, Surface32);
            if (game.activeLoad() != id || !game.videoFrame(id, 1, movie->current, {w, h, w*4, pixels.data(), EE_UI_BGRX8})) break;
            if (movie->current >= movie->frames) break;
            advance(movie.get());
        }
        if (game.activeLoad() == id) game.video(id, 1, EE_UI_VIDEO_ENDED);
    }

    void Media(Producer& game, uint64_t id, std::string map, std::string icon, std::vector<std::string> people)
    {
        static std::mutex decoder;
        std::lock_guard lock(decoder);
        if (game.activeLoad() != id) return;
        auto com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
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
            if (game.activeLoad() == id) Video(game, id, map);
        }
        catch (const std::exception& e)
        {
            spdlog::warn("GameUI: {}", e.what());
            if (game.activeLoad() == id) game.video(id, 1, EE_UI_VIDEO_FAILED);
        }
        if (SUCCEEDED(com)) CoUninitialize();
    }
}
