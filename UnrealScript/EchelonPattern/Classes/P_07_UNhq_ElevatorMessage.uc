//=============================================================================
// P_07_UNhq_ElevatorMessage
//=============================================================================
class P_07_UNhq_ElevatorMessage extends EPattern;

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
EleMSG:
	Log("");
	BeginConversation(TR_HEADQUARTER, 1, , , , , , , , , , , , , , true, false);
	Speech(Localize("P_07_UNhq_ElevatorMessage", "Speech_0001L", "Localization\\P_07_UNhq"), Sound'SCX_DL_Silences.Play_Silence_11s', 1, 0, , 0.0000000, false);
	EndConversation(false);
	AttacksNeverKill(true);
	End();
PEDEnd:
	End();
}
