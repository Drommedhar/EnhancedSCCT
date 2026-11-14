//=============================================================================
// P_07_UNhq_Timerbomb
//=============================================================================
class P_07_UNhq_Timerbomb extends EPattern;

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
		if (P.Name == 'ELambert0')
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
timerbomb:
	Log("timer of bomb");
	DisplaySleep(1200.0000000);
	Sleep(1200.0000000);
	CheckVariables(V07_UNhq(Level.VarObject).missionCompleted, PEDOT_NotEqual, 0, 'skipGameOver');
	ChangeVariableValue(V07_UNhq(Level.VarObject).TimeOver, 1, PEDVMT_SetTo);
	SendPatternEvent('P_07_UNhq_Bombdetonation', 'Bombdetonation');
skipGameOver:
	End();
PEDEnd:
	End();
}
