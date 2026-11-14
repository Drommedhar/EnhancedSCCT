//=============================================================================
// P_05_NuclearPlant_RetinalSoldier
//=============================================================================
class P_05_NuclearPlant_RetinalSoldier extends EPattern;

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
		if (P.Name == 'EDisplaceSoldier13')
		{
			Members[1] = P.Controller;
		}
		if (P.Name == 'EDisplaceSoldier12')
		{
			Members[2] = P.Controller;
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
RetinalRoomMovement:
	Log("When the player throw the windows the NPC go downstair for speak with other NPC friend. And after he return upstair");
	Goal_Set(1, GOAL_MoveTo, '666', 9, vect(-990.0000000, -1205.0000000, -614.0000000), , 'SoldierRetinal1WaitDown', , , , , MOVE_NotSpecified, , , , , , , , , 0.6000000, , , , , false);
	Goal_Set(1, GOAL_Wait, '666', 9, vect(-990.0000000, -1205.0000000, -614.0000000), , 'SoldierRetinal1WaitDown', , , , 15.0000000, MOVE_NotSpecified, , MOVE_NotSpecified, , , , , , , , , , , 0.2000000, , 0.0000000);
	Goal_Set(1, GOAL_MoveTo, '666', 9, vect(-981.2448120, -1404.7316895, -230.0000000), , 'SoldierRetinal1Wait', , , , , MOVE_NotSpecified, , , , , , , , , 0.6000000, , , , , false);
	End();
PEDEnd:
	End();
}
