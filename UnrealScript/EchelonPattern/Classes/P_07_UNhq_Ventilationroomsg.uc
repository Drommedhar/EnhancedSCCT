//=============================================================================
// P_07_UNhq_Ventilationroomsg
//=============================================================================
class P_07_UNhq_Ventilationroomsg extends EPattern;

#exec OBJ LOAD FILE=..\Sounds\SCX_DL_Silences.uax

var int MessageGiven;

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

	strOutput = strOutput @ "MessageGiven =" @ string(MessageGiven) $ "LINE_BREAK";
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
		MessageGiven = 0;
	}
}

auto state Pattern
{
PEDBegin:
ventilationmsg:
	Log("");
	CheckVariables(MessageGiven, PEDOT_NotEqual, 0, 'Endlabel');
	ChangeVariableValue(MessageGiven, 1, PEDVMT_SetTo);
	BeginConversation(TR_HEADQUARTER, 1, , , , , , , , , , , , , , true, false);
	Speech(Localize("P_07_UNhq_Ventilationroomsg", "Speech_0001L", "Localization\\P_07_UNhq"), Sound'SCX_DL_Silences.Play_Silence_11s', 1, 0, , 0.0000000, false);
	EndConversation(false);
Endlabel:
	End();
PEDEnd:
	End();
}
