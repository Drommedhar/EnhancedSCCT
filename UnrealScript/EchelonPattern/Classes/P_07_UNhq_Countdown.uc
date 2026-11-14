//=============================================================================
// P_07_UNhq_Countdown
//=============================================================================
class P_07_UNhq_Countdown extends EPattern;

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
Countdown:
	Log("Bombs timer start");
	SendPatternEvent('P_07_UNhq_Timerbomb', 'timerbomb');
	SendPatternEvent('P_07_UNhq_paralleltimer', 'paralleltimer');
PEDEnd:
	End();
}
