#include "stdafx.h"
#include "feature.hpp"
#include "scct_globals.hpp"

// -extractumd writes every file in dynamic-pc.umd into the install, then ends the process. A file that already
// exists is left alone, so the patch's own files survive and an interrupted run can simply be started again.

namespace
{
    // FFileManagerArc, after its Init has read the UMD's table
    constexpr ptrdiff_t Arc_Wad   = 0x08;   // const TCHAR*, the UMD's file name, relative to System
    constexpr ptrdiff_t Arc_Items = 0x20;   // TArray<FArchiveItem>

    // FArchiveItem. The name is relative to the install root, e.g. System\... or Data\...
    constexpr size_t    Item_Stride = 0x18;
    constexpr ptrdiff_t Item_Name   = 0x00;   // FString
    constexpr ptrdiff_t Item_Offset = 0x0C;
    constexpr ptrdiff_t Item_Size   = 0x10;

    bool ExtractRequested()
    {
        const wchar_t* cmd = GetCommandLineW();
        if (!cmd)
            return false;
        std::wstring line(cmd);
        std::transform(line.begin(), line.end(), line.begin(), ::towlower);
        return line.find(L" -extractumd") != std::wstring::npos;
    }

    std::string Narrow(const std::wstring& text)
    {
        int size = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
        std::string result(size > 0 ? size : 0, '\0');
        if (size > 0)
            WideCharToMultiByte(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), result.data(), size, nullptr, nullptr);
        return result;
    }

    // Progress goes to the log and to whatever started us: a console (ExtractUMD.cmd), a redirected stdout, or,
    // when started from Explorer or a shortcut, a console of our own
    HANDLE g_out = nullptr;
    bool g_outIsConsole = false;
    bool g_ownConsole = false;

    void OpenOutput()
    {
        HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
        if (out && out != INVALID_HANDLE_VALUE && GetFileType(out) != FILE_TYPE_UNKNOWN && GetFileType(out) != FILE_TYPE_CHAR)
        {
            g_out = out;
            return;
        }
        if (!AttachConsole(ATTACH_PARENT_PROCESS))
        {
            g_ownConsole = AllocConsole() != FALSE;
            if (!g_ownConsole)
                return;
            SetConsoleTitleW(L"ZeroLux (Extracting game files)");
        }

        HANDLE con = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (con != INVALID_HANDLE_VALUE)
        {
            g_out = con;
            g_outIsConsole = true;
        }
    }

    template <typename... Args>
    void Say(std::format_string<Args...> fmt, Args&&... args)
    {
        std::string text = std::format(fmt, std::forward<Args>(args)...);
        spdlog::info("UmdExtract: {}", text);
        if (!g_out)
            return;

        DWORD written = 0;
        if (g_outIsConsole)
        {
            int size = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0);
            std::wstring wide(size > 0 ? size : 0, L'\0');
            if (size > 0)
                MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), wide.data(), size);
            wide += L"\r\n";
            WriteConsoleW(g_out, wide.c_str(), static_cast<DWORD>(wide.size()), &written, nullptr);
        }
        else
        {
            text += "\r\n";
            WriteFile(g_out, text.c_str(), static_cast<DWORD>(text.size()), &written, nullptr);
        }
    }

    std::string Count(int64_t value)
    {
        std::string digits = std::to_string(value);
        for (int i = static_cast<int>(digits.size()) - 3; i > (value < 0 ? 1 : 0); i -= 3)
            digits.insert(i, ",");
        return digits;
    }

    // Rejects anything that could land outside the install root
    // Our own console closes with the process, so hold it open until the result has been read
    void WaitForKey()
    {
        HANDLE in = CreateFileW(L"CONIN$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (in == INVALID_HANDLE_VALUE)
            return;

        FlushConsoleInputBuffer(in);
        INPUT_RECORD record{};
        DWORD read = 0;
        while (ReadConsoleInputW(in, &record, 1, &read) && read == 1)
            if (record.EventType == KEY_EVENT && record.Event.KeyEvent.bKeyDown)
                break;
        CloseHandle(in);
    }

    bool IsSafeRelative(const std::filesystem::path& path)
    {
        if (path.empty() || path.has_root_name() || path.has_root_directory())
            return false;
        for (const auto& part : path)
            if (part == L"..")
                return false;
        return true;
    }

    bool CopyRange(HANDLE umd, uint32_t offset, uint32_t size, const std::filesystem::path& dest, std::vector<uint8_t>& buffer)
    {
        LARGE_INTEGER at{};
        at.QuadPart = offset;
        if (!SetFilePointerEx(umd, at, nullptr, FILE_BEGIN))
            return false;

        HANDLE out = CreateFileW(dest.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (out == INVALID_HANDLE_VALUE)
            return false;

        bool ok = true;
        for (uint32_t left = size; ok && left > 0;)
        {
            DWORD chunk = static_cast<DWORD>(std::min<size_t>(left, buffer.size()));
            DWORD got = 0, put = 0;
            ok = ReadFile(umd, buffer.data(), chunk, &got, nullptr) && got == chunk
                && WriteFile(out, buffer.data(), chunk, &put, nullptr) && put == chunk;
            left -= chunk;
        }

        DWORD error = ok ? ERROR_SUCCESS : GetLastError();
        CloseHandle(out);
        SetLastError(error);
        return ok;
    }

    int Extract()
    {
        auto wrapper = static_cast<uint8_t*>(scct::GFileManagerDynamic);
        if (!wrapper || wrapper == scct::GFileManager)
        {
            Say("Can't find dynamic-pc.umd, nothing to extract.");
            return 2;
        }

        auto wad = *reinterpret_cast<const wchar_t**>(wrapper + Arc_Wad);
        const auto& items = *reinterpret_cast<const scct::ScctTArray*>(wrapper + Arc_Items);
        if (!wad || items.ArrayNum <= 0 || !scct::IsReadable(items.Data, static_cast<size_t>(items.ArrayNum) * Item_Stride))
        {
            Say("Can't read the file table of dynamic-pc.umd (wrapper {:08X}, {} items).", reinterpret_cast<uintptr_t>(wrapper), items.ArrayNum);
            return 3;
        }

        // Relative paths, as the engine itself resolves them against the working directory (System)
        std::error_code ec;
        auto system = std::filesystem::current_path(ec);
        auto root = system.parent_path();
        auto umdPath = system / wad;

        HANDLE umd = CreateFileW(umdPath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (umd == INVALID_HANDLE_VALUE)
        {
            Say("Can't open {} (error {}).", Narrow(umdPath.wstring()), GetLastError());
            return 3;
        }

        spdlog::info("UmdExtract: {} into {}", Narrow(umdPath.wstring()), Narrow(root.wstring()));
        Say("Extracting {} files from {}...", Count(items.ArrayNum), Narrow(std::wstring(wad)));

        std::vector<uint8_t> buffer(1 << 20);
        int written = 0, skipped = 0, failed = 0;
        uint64_t bytes = 0;

        for (int32_t i = 0; i < items.ArrayNum; ++i)
        {
            auto item = static_cast<const uint8_t*>(items.Data) + i * Item_Stride;
            const auto& nameArray = *reinterpret_cast<const scct::ScctTArray*>(item + Item_Name);
            std::wstring name = nameArray.ArrayNum > 0 && nameArray.Data ? static_cast<const wchar_t*>(nameArray.Data) : L"";
            auto offset = *reinterpret_cast<const uint32_t*>(item + Item_Offset);
            auto size = *reinterpret_cast<const uint32_t*>(item + Item_Size);

            std::replace(name.begin(), name.end(), L'/', L'\\');
            std::filesystem::path relative(name);
            if (!IsSafeRelative(relative))
            {
                Say("Refused unsafe name '{}'", Narrow(name));
                ++failed;
                continue;
            }

            auto dest = root / relative;
            if (GetFileAttributesW(dest.c_str()) != INVALID_FILE_ATTRIBUTES)
            {
                ++skipped;
                continue;
            }

            std::filesystem::create_directories(dest.parent_path(), ec);

            // Written under a temporary name first, so a killed run never leaves a truncated file that would be skipped
            auto part = dest;
            part += L".part";
            if (!CopyRange(umd, offset, size, part, buffer) || !MoveFileExW(part.c_str(), dest.c_str(), MOVEFILE_WRITE_THROUGH))
            {
                DWORD error = GetLastError();
                DeleteFileW(part.c_str());
                Say("Failed {} (error {})", Narrow(name), error);
                ++failed;
                continue;
            }

            ++written;
            bytes += size;
            if (written % 1000 == 0)
                Say("{} / {}", Count(i + 1), Count(items.ArrayNum));
        }

        CloseHandle(umd);
        spdlog::info("UmdExtract: {} MB written", bytes / (1024 * 1024));
        Say("Extraction {}: {} files written, {} skipped, {} failed.",
            failed ? "failed" : "complete", Count(written), Count(skipped), Count(failed));
        return failed ? 1 : 0;
    }
}

FEATURE(PostInit, UmdExtract)
{
    if (!ExtractRequested())
        return;

    OpenOutput();
    int code = Extract();
    spdlog::default_logger()->flush();

    if (g_ownConsole)
    {
        Say("Press any key to continue . . .");
        WaitForKey();
    }

    // The engine is never built in this mode, so use TerminateProcess instead of ExitProcess
    TerminateProcess(GetCurrentProcess(), static_cast<UINT>(code));
}
