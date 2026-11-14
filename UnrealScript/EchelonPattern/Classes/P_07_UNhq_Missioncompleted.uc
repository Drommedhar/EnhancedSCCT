//=============================================================================
// P_07_UNhq_Missioncompleted
//=============================================================================
class P_07_UNhq_Missioncompleted extends EPattern;

#exec OBJ LOAD FILE=..\Sounds\SCX_DL_Silences.uax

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
Missionok:
	Log("");
	CheckVariables(V07_UNhq(Level.VarObject).TimeOver, PEDOT_NotEqual, 0, 'skipWin');
	ChangeVariableValue(V07_UNhq(Level.VarObject).missionCompleted, 1, PEDVMT_SetTo);
	BeginConversation(TR_HEADQUARTER, 1, , , , , , , , , , , , , , true, false);
	Speech(Localize("P_07_UNhq_Missioncompleted", "Speech_0001L", "Localization\\P_07_UNhq"), Sound'SCX_DL_Silences.Play_Silence_07s', 1, 0, , 0.0000000, false);
	EndConversation(false);
	SendPatternEvent('P_07_UNhq_Objectives', 'mainobjsuccess');
	Sleep(5.0000000);
	EndMission(true, 0);
skipWin:
	End();
PEDEnd:
	End();
}
