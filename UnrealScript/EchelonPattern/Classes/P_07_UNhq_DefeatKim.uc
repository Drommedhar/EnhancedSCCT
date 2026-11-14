//=============================================================================
// P_07_UNhq_DefeatKim
//=============================================================================
class P_07_UNhq_DefeatKim extends EPattern;

#exec OBJ LOAD FILE=..\Sounds\SCX_DL_Silences.uax

var int killkim;

function EventCallBack(EAIEvent Event, Actor TriggerActor)
{
	if (!bDisableMessages)
	{
		switch (Event.EventType)
		{
			case AI_DEAD:
				EventJump('killkim');
				break;
			case AI_UNCONSCIOUS:
				EventJump('killkim');
				break;
			default:
				break;
		}
	}
}

function string GetVariableValueStrings()
{
	local string strOutput;

	strOutput = strOutput @ "killkim =" @ string(killkim) $ "LINE_BREAK";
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
		if (P.Name == 'EElite3')
		{
			Members[2] = P.Controller;
		}
	}
	if (!bInit)
	{
		bInit = true;
		killkim = 0;
	}
}

auto state Pattern
{
PEDBegin:
killkim:
	Log("");
	CheckVariables(killkim, PEDOT_NotEqual, 0, 'skipkim');
	ChangeVariableValue(killkim, 1, PEDVMT_SetTo);
	RemoveObjectiveFromMission("OBJ_57_P_40", PSOS_Completed);
	BeginConversation(TR_HEADQUARTER, 1, , , , , , , , , , , , , , true, false);
	Speech(Localize("P_07_UNhq_DefeatKim", "Speech_0001L", "Localization\\P_07_UNhq"), Sound'SCX_DL_Silences.Play_Silence_07s', 1, 0, , 0.0000000, false);
	EndConversation(false);
	ChangeVariableValue(V07_UNhq(Level.VarObject).DoorsOpenTrigger, 1, PEDVMT_IncreaseBy);
	CheckVariables(V07_UNhq(Level.VarObject).DoorsOpenTrigger, PEDOT_Equal, 1, 'skipkim');
	SendUnrealEvent('sesamo', 'Trigger');
skipkim:
	End();
PEDEnd:
	End();
}
