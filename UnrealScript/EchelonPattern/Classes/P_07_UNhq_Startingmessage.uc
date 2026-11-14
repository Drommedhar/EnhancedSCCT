//=============================================================================
// P_07_UNhq_Startingmessage
//=============================================================================
class P_07_UNhq_Startingmessage extends EPattern;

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
Briefing:
	Log("Lamber start message");
	BeginConversation(TR_HEADQUARTER, 1, , , , , , , , , , , , , , true, false);
	Speech(Localize("P_07_UNhq_Startingmessage", "Speech_0001L", "Localization\\P_07_UNhq"), Sound'SCX_DL_Silences.Play_Silence_11s', 1, 0, , 0.0000000, false);
	EndConversation(false);
	SendPatternEvent('P_07_UNhq_BaseAlert', 'NumberOneAlarmCheck');
	AttacksNeverKill(false);
	End();
PEDEnd:
	End();
}
