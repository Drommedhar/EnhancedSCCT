//=============================================================================
// P_05_NuclearPlant_Scientist
//=============================================================================
class P_05_NuclearPlant_Scientist extends EPattern;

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

function string GetVariableValueStrings()
{
	local string strOutput;

	return strOutput;
}

function InitPattern()
{
	local Pawn P;

	super.InitPattern();
	foreach DynamicActors(Class'Engine.Pawn', P)
	{
		if (P.Name == 'EDisplaceSoldier16')
		{
			Members[1] = P.Controller;
		}
	}
	if (!bInit)
	{
		bInit = true;
	}
}

auto state Pattern
{
PEDBegin:
ScientistMovement:
	Log("");
	Goal_Set(1, GOAL_MoveTo, '666', 9, vect(3032.8725586, -2043.7418213, -102.0000000), , 'StopScientist', , , , , MOVE_StandWalk, , , , , , , , , 0.6000000, , , , , false);
	Goal_Set(1, GOAL_Wait, '666', 8, vect(3046.2668457, -2041.1250000, -94.0000000), , 'StopScientist', , , , 10.0000000, MOVE_NotSpecified, , MOVE_NotSpecified, , , , , , , , , , , 0.2000000, , 0.0000000);
	Goal_Set(1, GOAL_MoveTo, '666', 9, vect(3036.0305176, -1857.1873779, -94.0000000), , 'StopScientist_2', , , , , MOVE_StandWalkSlow, , , , , , , , , 0.6000000, , , , , false);
	Goal_Set(1, GOAL_Wait, '666', 8, vect(3048.4248047, -1855.5705566, -94.0000000), , 'StopScientist_2', , , , 7.0000000, MOVE_NotSpecified, , MOVE_NotSpecified, , , , , , , , , , , 0.2000000, , 0.0000000);
	Goal_Set(1, GOAL_MoveTo, '666', 9, vect(3040.5249023, -1663.7999268, -102.0000000), , 'StopScientist_3', , , , , MOVE_StandWalkSlow, , , , , , , , , 0.6000000, , , , , false);
	Goal_Set(1, GOAL_Wait, '666', 8, vect(3052.9191895, -1662.1831055, -102.0000000), , 'StopScientist_3', , , , 200.0000000, MOVE_NotSpecified, , MOVE_NotSpecified, , , , , , , , , , , 0.2000000, , 0.0000000);
	End();
PEDEnd:
	End();
}
