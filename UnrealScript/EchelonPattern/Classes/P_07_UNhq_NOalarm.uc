//=============================================================================
// P_07_UNhq_NOalarm
//=============================================================================
class P_07_UNhq_NOalarm extends EPattern;

#exec OBJ LOAD FILE=..\Sounds\SCX_DL_Silences.uax

function EventCallBack(EAIEvent Event, Actor TriggerActor)
{
	if (!bDisableMessages)
	{
		switch (Event.EventType)
		{
			case AI_ALARM:
				EventJump('NOalarm');
				break;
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
NOalarm:
	Log("game over when on of alams is activated");
	BeginConversation(TR_HEADQUARTER, 1, , , , , , , , , , , , , , true, false);
	Speech(Localize("P_07_UNhq_NOalarm", "Speech_0001L", "Localization\\P_07_UNhq"), Sound'SCX_DL_Silences.Play_Silence_07s', 1, 0, , 0.0000000, false);
	EndConversation(false);
	EndMission(false, 0);
PEDEnd:
	End();
}
