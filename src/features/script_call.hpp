#pragma once

// The game's script functions, called on one of its objects as the engine calls them (UObject::ProcessEvent), for the
// features that drive the game the way a console command would (console_restore.cpp)
namespace GameScript
{
    // Calls the object's function of that name with its parameters laid out as the script declares them (the return
    // value last); false when the game has no such function
    bool Call(void* object, const wchar_t* function, void* parms);
    // Runs a console command on an actor as if typed (Actor.ConsoleCommand); its output goes to the log
    bool ConsoleCommand(void* actor, const wchar_t* command);
}
