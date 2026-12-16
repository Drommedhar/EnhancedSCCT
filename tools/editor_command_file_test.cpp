#include "../src/features/editor_command_file.hpp"

#include <cassert>

int main()
{
    auto skins = EditorCommandFile::Assignment(L"plugin setprop Tower Skins (None,Material'Pkg.Red')");
    assert(skins.target == L"Tower" && skins.property == L"Skins" && skins.value == L"(None,Material'Pkg.Red')");
    auto shader = EditorCommandFile::Assignment(L"PLUGIN SETPROP MyLevel.Group.Test Diffuse Texture'Pkg.Blue'");
    assert(shader.target == L"MyLevel.Group.Test" && shader.value == L"Texture'Pkg.Blue'");
    assert(EditorCommandFile::Assignment(L"PLUGIN SETPROP Foo Skins").target.empty());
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

    assert(EditorCommandFile::PluginVerb(L"plugin copyt3d FILE=\"D:\\a b\\level.t3d\"") == L"COPYT3D");
    assert(EditorCommandFile::PluginVerb(L"PLUGINS COPY").empty());
    assert(EditorCommandFile::PluginVerb(L"MAP LOAD FILE=x").empty());
    assert(EditorCommandFile::Value(L"PLUGIN COPYT3D FILE=\"D:\\a b\\level.t3d\"", L"FILE") == L"D:\\a b\\level.t3d");
    assert(EditorCommandFile::Value(L"OBJ EXPORT NAME=x PROFILE=y FILE=z.ase", L"FILE") == L"z.ase");
    assert(EditorCommandFile::Value(L"MAP LOAD", L"FILE").empty());
}
