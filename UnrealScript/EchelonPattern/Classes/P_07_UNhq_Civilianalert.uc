//=============================================================================
// P_07_UNhq_Civilianalert
//=============================================================================
class P_07_UNhq_Civilianalert extends EPattern;

#exec OBJ LOAD FILE=..\Sounds\SCX_Barks_Fight_UsaInexp.uax

function EventCallBack(EAIEvent Event, Actor TriggerActor)
{
	if (!bDisableMessages)
	{
		switch (Event.EventType)
		{
			case AI_SEE_ENEMY_ALERT:
				EventJump('civalert');
				break;
			case AI_SEE_ENEMY_BARELY:
				EventJump('civalert');
				break;
			case AI_SEE_ENEMY_MOSTLY:
				EventJump('civalert');
				break;
			case AI_SEE_ENEMY_PARTIALLY:
				EventJump('civalert');
				break;
			case AI_SEE_ENEMY_SURPRISED:
				EventJump('civalert');
				break;
			case AI_STRESSLEVEL_CHANGED:
				EventJump('civalert');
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
		if (P.Name == 'EAIGenericNPC6')
		{
			Members[1] = P.Controller;
		}
		if (P.Name == 'EAIGenericNPC1')
		{
			Members[2] = P.Controller;
		}
		if (P.Name == 'EAIGenericNPC3')
		{
			Members[3] = P.Controller;
		}
		if (P.Name == 'EAIGenericNPC4')
		{
			Members[4] = P.Controller;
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
civalert:
	Log("Civilian alert behavior");
	PopUpMessage("Localization\\P_07_UNhq", "P_07_UNhq_Civilianalert", "POPUPMESSAGE_0001", false, false);
	PlaySound(Sound'SCX_Barks_Fight_UsaInexp.Play_random_INU_Fig_Civ_Sca', SLOT_Voice);
	End();
PEDEnd:
	End();
}
