//=============================================================================
// P_06_Hokkaido_LevelPattern
//=============================================================================
class P_06_Hokkaido_LevelPattern extends EPattern;

// FLAGS ///////////////////////////////////////////////////////////////////////


// EVENTS //////////////////////////////////////////////////////////////////////

function EventCallBack(EAIEvent Event, Actor TriggerActor)
{
    if (!bDisableMessages)
    {
        switch (Event.EventType)
        {
        case AI_DEAD:
            if (TriggerActor == Members[2])
                EventJump('NedichDied');
            else if (TriggerActor == Members[1])
                EventJump('CivilianDied');
            else if (TriggerActor == Members[3])
                EventJump('CivilianDied');
        default:
            break;
        }
    }
}

// GetVariableValueStrings
function String GetVariableValueStrings()
{
    local String strOutput;


    return strOutput;
}

function InitPattern()
{
    local Pawn P;

    Super.InitPattern();

    ForEach DynamicActors(class'Pawn', P)
    {
        if (P.name == 'EJapaneseServant0')
            Members[1] = P.controller;
        if (P.name == 'EMilanNedich0')
            Members[2] = P.controller;
        if (P.name == 'EJapaneseServant1')
            Members[3] = P.controller;
    }

    if (!bInit)
    {
		bInit = true;
    }

}


// PATTERN /////////////////////////////////////////////////////////////////////

auto state Pattern
{

PEDBegin:
    Log("Checks for civilian's death all the way through the level");
CivilianDied:
    Log("If a civilian dies");
    SendPatternEvent('Comms', 'CiviliansWarningA');
    End();
NedichDied:

    Log("If Nedich died, send a Lambert communication");

    ChangeVariableValue(V06_Hokkaido(Level.VarObject).NedichDied, 1, PEDVMT_SetTo);
    SendPatternEvent('Obj', 'NedichObjDone');
    SendPatternEvent('Comms', 'NedishDied');

    End();
PEDEnd:
    End();
}

