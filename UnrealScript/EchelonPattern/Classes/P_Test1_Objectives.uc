//=============================================================================
// P_Test1_Objectives
//=============================================================================
class P_Test1_Objectives extends EPattern;

function EventCallBack(EAIEvent Event, Actor TriggerActor)
{
	if (!bDisableMessages)
	{
		switch (Event.EventType)
		{
			case AI_DEAD:
				if (TriggerActor == Members[1])
				{
					EventJump('GiordanoKilled');
				}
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
		if (P.Name == 'EDisplaceElite0')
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
firstobjective:
	Log("Sam must kill the chair man");
	AddObjectiveToMission("Localization\\P_test1", "P_Test1_Objectives", "Objective_0001", "Chairman", PSOT_Primary, 100, PSOT_Objective_Everyone, 0.0000000, 10, "Objective_0002");
	End();
GiordanoKilled:
	Log("if he dies!");
	RemoveObjectiveFromMission("Chairman", PSOS_Completed);
	End();
PEDEnd:
	End();
}
