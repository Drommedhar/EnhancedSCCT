//=============================================================================
// P_09_SeoulTwo_Fin
//=============================================================================
class P_09_SeoulTwo_Fin extends EPattern;

// FLAGS ///////////////////////////////////////////////////////////////////////


// EVENTS //////////////////////////////////////////////////////////////////////

function EventCallBack(EAIEvent Event, Actor TriggerActor)
{
    if (!bDisableMessages)
    {
        switch (Event.EventType)
        {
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
    Log("this is the end scene for the level");
Explosion:
    Log("");
    End();
PostTarget:
    Log("after plane is designated");
    ChangeVariableValue(V09_SeoulTwo(Level.VarObject).Laser_Complete, 1, PEDVMT_SetTo);
    SendPatternEvent('MarketTwo', 'Run');
    SendPatternEvent('MasterController', 'Explode');
    SendPatternEvent('HQcom', 'Fin');
    SendUnrealEvent('finblock');
    Sleep(18);
    SendUnrealEvent('Missile');
    End();
Fin:
    Log("fin- where objectives are checked");
PilotCheck:
	Log("checks pilot objectives");
    CheckVariables(V09_SeoulTwo(Level.VarObject).PilotA_dead, PEDOT_Equal, 1, 'skip_pilot');
    CheckVariables(V09_SeoulTwo(Level.VarObject).PilotB_dead, PEDOT_Equal, 1, 'skip_pilot');
    CheckVariables(V09_SeoulTwo(Level.VarObject).PilotAsafe, PEDOT_Equal, 0, 'skip_pilot');
    CheckVariables(V09_SeoulTwo(Level.VarObject).PilotBsafe, PEDOT_Equal, 0, 'skip_pilot');
    AddObjectiveToMission("Localization\\P_09_SeoulTwo", "P_09_SeoulTwo_Fin", "Objective_0001", "OBJ_09_N_20 ", PSOT_Bonus, 0, PSOT_Objective_Everyone, 0, 0, "Objective_0003");
    RemoveObjectiveFromMission("OBJ_09_N_20 ", PSOS_Completed);
skip_pilot:
    Log("");
    CheckVariables(V09_SeoulTwo(Level.VarObject).IFV1_destroyed, PEDOT_Equal, 0, 'objectives');
    CheckVariables(V09_SeoulTwo(Level.VarObject).IFV2_destroyed, PEDOT_Equal, 0, 'objectives');
    AddObjectiveToMission("Localization\\P_09_SeoulTwo", "P_09_SeoulTwo_Fin", "Objective_0002", "OBJ_09_N_10 ", PSOT_Bonus, 0, PSOT_Objective_Everyone, 0, 0, "Objective_0004");
    RemoveObjectiveFromMission("OBJ_09_N_10 ", PSOS_Completed);
objectives:
    Log("comes to complete objectives");
    RemoveObjectiveFromMission("OBJ_09_P_30", PSOS_Completed);
    EndMission(true, 0);
    End();
PEDEnd:
    End();
}

