//=============================================================================
// P_05_NuclearPlant_PompaShow
//=============================================================================
class P_05_NuclearPlant_PompaShow extends EPattern;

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
		if (P.Name == 'EDisplaceSoldier10')
		{
			Members[1] = P.Controller;
		}
		if (P.Name == 'EDisplaceSoldier8')
		{
			Members[2] = P.Controller;
		}
		if (P.Name == 'EDisplaceSoldier1')
		{
			Members[3] = P.Controller;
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
StartShowPompa:
	Log("");
	Goal_Set(1, GOAL_MoveTo, '666', 8, vect(373.6692505, -1082.8870850, -489.0000000), , 'WaitSoldier2', , , , , MOVE_StandWalk, , , , , , , , , 0.6000000, , , , , false);
	Goal_Set(2, GOAL_MoveTo, '666', 8, vect(450.2062073, -1002.5390015, -488.0000000), , 'WaitSoldier3', , , , , MOVE_StandWalk, , , , , , , , , 0.6000000, , , , , false);
	Goal_Set(3, GOAL_MoveTo, '666', 8, vect(917.1795044, -705.0376587, -360.0000000), , 'WaitSoldier4', , , , , MOVE_StandWalk, , , , , , , , , 0.6000000, , , , , false);
	Goal_Set(1, GOAL_Wait, '666', 9, vect(373.6692505, -1082.8870850, -489.0000000), , 'WaitSoldier2', , , , 13.0000000, MOVE_NotSpecified, , MOVE_NotSpecified, , , , , , , , , , , 0.2000000, , 0.0000000);
	Goal_Set(2, GOAL_Wait, '666', 9, vect(450.2062073, -1002.5390015, -488.0000000), , 'WaitSoldier3', , , , 13.0000000, MOVE_NotSpecified, , MOVE_NotSpecified, , , , , , , , , , , 0.2000000, , 0.0000000);
	Goal_Set(3, GOAL_Wait, '666', 9, vect(917.1795044, -705.0376587, -360.0000000), , 'WaitSoldier4', , , , 13.0000000, MOVE_NotSpecified, , MOVE_NotSpecified, , , , , , , , , , , 0.2000000, , 0.0000000);
	WaitForGoal(GOAL_Wait, 1, , '666');
	WaitForGoal(GOAL_Wait, 2, , 'None');
	WaitForGoal(GOAL_Wait, 3, , 'None');
	Goal_Set(1, GOAL_Patrol, '666', 9, , , , 'Patrol_Pompa_2');
	Goal_Set(2, GOAL_Patrol, '666', 9, , , , 'Patrol_Pompa_3');
	Goal_Set(3, GOAL_Patrol, '666', 9, , , , 'Patrol_Pompa_4');
	End();
PEDEnd:
	End();
}
