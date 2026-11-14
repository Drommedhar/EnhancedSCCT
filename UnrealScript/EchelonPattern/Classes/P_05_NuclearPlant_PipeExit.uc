//=============================================================================
// P_05_NuclearPlant_PipeExit
//=============================================================================
class P_05_NuclearPlant_PipeExit extends EPattern;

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
		if (P.Name == 'EDisplaceSoldier28')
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
ExitSoldierPipe:
	Log("The soldier wxit from door when the player throw the EAIZone");
	Goal_Set(1, GOAL_MoveTo, '666', 9, vect(-2740.1469727, -4482.4960938, -992.0000000), , 'WaitSoldier4PipeReturn', , , , , MOVE_NotSpecified, , , , , , , , , 0.6000000, , , , , false);
	Goal_Set(1, GOAL_Wait, '666', 8, vect(-2740.1469727, -4482.4960938, -992.0000000), , 'WaitSoldier4Pipe', , , , 8.0000000, MOVE_NotSpecified, , MOVE_NotSpecified, , , , , , , , , , , 0.2000000, , 0.0000000);
	Goal_Set(1, GOAL_MoveTo, '666', 9, vect(-2671.3500977, -4669.3813477, -597.0000000), , 'WaitSoldier4PipeReturn', , , , , MOVE_NotSpecified, , , , , , , , , 0.6000000, , , , , false);
	End();
ExitSoldierPipeSecondTime:
	Log("Soldier come out second time");
	Goal_Set(1, GOAL_MoveTo, '666', 9, vect(-2616.7104492, -3709.8374023, -992.0000000), , 'WaitSoldier4PipeReturn', , , , , MOVE_NotSpecified, , , , , , , , , 0.6000000, , , , , false);
	Goal_Set(1, GOAL_Wait, '666', 8, vect(-2616.7104492, -3709.8374023, -992.0000000), , 'WaitSoldier4PipeReturn', , , , 10.0000000, MOVE_NotSpecified, , MOVE_NotSpecified, , , , , , , , , , , 0.2000000, , 0.0000000);
	Goal_Set(1, GOAL_MoveTo, '666', 9, vect(-2665.2939453, -4689.2226562, -993.0000000), , , , , , , MOVE_NotSpecified, , , , , , , , , 0.6000000, , , , , false);
	End();
PEDEnd:
	End();
}
