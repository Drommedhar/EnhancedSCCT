//=============================================================================
// P_05_NuclearPlant_SoldierControl
//=============================================================================
class P_05_NuclearPlant_SoldierControl extends EPattern;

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
		if (P.Name == 'EDisplaceSoldier31')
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
ExitControl:
	Log("");
	Goal_Set(1, GOAL_MoveTo, '666', 9, vect(-2347.1660156, -1949.3826904, -756.0000000), , 'ControlWait', , , , , MOVE_StandWalkSearchStressed, , , , , , , , , 0.6000000, , , , , false);
	Goal_Set(1, GOAL_Wait, '666', 8, vect(-2347.1660156, -1949.3826904, -756.0000000), , 'ControlWait', , , , 15.0000000, MOVE_NotSpecified, , MOVE_StandWalkSearchStressed, , , , , , , , , , , 0.2000000, , 0.0000000);
	Goal_Set(1, GOAL_MoveTo, '666', 9, vect(-2770.6857910, -1952.2453613, -752.0000000), , 'ControlWait_2', , , , , MOVE_NotSpecified, , , , , , , , , 0.6000000, , , , , false);
	End();
PEDEnd:
	End();
}
