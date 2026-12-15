#include "../src/features/editor_command_file.hpp"

#include <cassert>

int main()
{
    auto commands = EditorCommandFile::Parse(
        L"# Load the stock map\r\n"
        L"\r\n"
        L"MAP LOAD FILE=..\\Data\\Maps\\01_Lighthouse.scl\n"
        L"MAP SAVE FILE=..\\Data\\Maps\\Remake\\01_Lighthouse.scl\r\n"
        L"QUIT\n");

    assert(commands.size() == 3);
    assert(commands[0] == L"MAP LOAD FILE=..\\Data\\Maps\\01_Lighthouse.scl");
    assert(commands[1] == L"MAP SAVE FILE=..\\Data\\Maps\\Remake\\01_Lighthouse.scl");
    assert(commands[2] == L"QUIT");
}
