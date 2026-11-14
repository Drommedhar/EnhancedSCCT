//=============================================================================
// P_07_UNhq_CivilianCry
//=============================================================================
class P_07_UNhq_CivilianCry extends EPattern;

#exec OBJ LOAD FILE=..\Sounds\SCX_Barks_OrganicInexperience.uax

function EventCallBack(EAIEvent Event, Actor TriggerActor)
{
	if (!bDisableMessages)
	{
		switch (Event.EventType)
		{
			case AI_SEE_ENEMY_BARELY:
				EventJump('civiliancry');
				break;
			case AI_SEE_ENEMY_MOSTLY:
				EventJump('civiliancry');
				break;
			case AI_SEE_ENEMY_PARTIALLY:
				EventJump('civiliancry');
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
	}
	if (!bInit)
	{
		bInit = true;
	}
}

auto state Pattern
{
PEDBegin:
civiliancry:
	Log("");
	PlaySound(Sound'SCX_Barks_OrganicInexperience.Play_random_INU_Org_Fal_Hig', SLOT_SFXNoOcc);
	End();
PEDEnd:
	End();
}
