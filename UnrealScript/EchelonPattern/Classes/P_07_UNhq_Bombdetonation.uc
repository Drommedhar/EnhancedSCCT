//=============================================================================
// P_07_UNhq_Bombdetonation
//=============================================================================
class P_07_UNhq_Bombdetonation extends EPattern;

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
	}
	if (!bInit)
	{
		bInit = true;
	}
}

auto state Pattern
{
PEDBegin:
Bombdetonation:
	Log("");
	ShakeCamera(500, 10000, 250);
	FadeToBlack(false);
	EndMission(false, 0);
PEDEnd:
	End();
}
