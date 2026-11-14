//=============================================================================
// P_07_UNhq_InterogateKim
//=============================================================================
class P_07_UNhq_InterogateKim extends EPattern;

#exec OBJ LOAD FILE=..\Sounds\SCX_Voice_07Battery.uax

function EventCallBack(EAIEvent Event, Actor TriggerActor)
{
	if (!bDisableMessages)
	{
		switch (Event.EventType)
		{
			case AI_GRABBED:
				EventJump('Interogate');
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
		if (P.Name == 'EElite3')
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
Interogate:
	Log("Interogate KIM");
	BeginConversation(TR_INTERROGATION, 1, , , , , , , , , , , , , , true, false);
	Talk(Sound'SCX_Voice_07Battery.Play_INT_07_000_02Kwa', 1, , , 0.0000000, false);
	EndConversation(false);
	End();
PEDEnd:
	End();
}
