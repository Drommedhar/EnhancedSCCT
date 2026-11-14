//=============================================================================
// P_07_UNhq_NOkill04
//=============================================================================
class P_07_UNhq_NOkill04 extends EPattern;

#exec OBJ LOAD FILE=..\Sounds\SCX_DL_Silences.uax

function EventCallBack(EAIEvent Event, Actor TriggerActor)
{
	if (!bDisableMessages)
	{
		switch (Event.EventType)
		{
			case AI_DEAD:
				EventJump('NOkill04');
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
		if (P.Name == 'EAIGenericNPC6')
		{
			Members[2] = P.Controller;
		}
		if (P.Name == 'EAIGenericNPC2')
		{
			Members[3] = P.Controller;
		}
		if (P.Name == 'EAIGenericNPC19')
		{
			Members[4] = P.Controller;
		}
		if (P.Name == 'EAIGenericNPC11')
		{
			Members[5] = P.Controller;
		}
		if (P.Name == 'EAIGenericNPC20')
		{
			Members[6] = P.Controller;
		}
		if (P.Name == 'EAIGenericNPC2')
		{
			Members[7] = P.Controller;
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
NOkill04:
	Log("game over when players kill guards or civilians");
	CheckVariables(V07_UNhq(Level.VarObject).NokillStart, PEDOT_NotEqual, 0, 'skipkill');
	ChangeVariableValue(V07_UNhq(Level.VarObject).NokillStart, 1, PEDVMT_SetTo);
	BeginConversation(TR_HEADQUARTER, 1, , , , , , , , , , , , , , true, false);
	Speech(Localize("P_07_UNhq_NOkill04", "Speech_0001L", "Localization\\P_07_UNhq"), Sound'SCX_DL_Silences.Play_Silence_07s', 1, 0, , 0.0000000, false);
	EndConversation(false);
	EndMission(false, 0);
skipkill:
	End();
PEDEnd:
	End();
}
