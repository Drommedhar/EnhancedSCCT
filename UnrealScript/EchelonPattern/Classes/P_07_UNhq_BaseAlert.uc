//=============================================================================
// P_07_UNhq_BaseAlert
//=============================================================================
class P_07_UNhq_BaseAlert extends EPattern;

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
BaseAlert:
	Log("alarm for last floor");
NumberOneAlarmCheck:
	Log("Checks if alarm one is sounded");
	Sleep(3.0000000);
	CheckAlertLevel(0, 'CommOneAlarmCheck');
	Jump('NumberOneAlarmCheck');
	End();
CommOneAlarmCheck:
	Log("Launches alarm comm one.");
	PopUpMessage("Localization\\P_07_UNhq", "P_07_UNhq_BaseAlert", "POPUPMESSAGE_0002", false, true);
	Jump('NumberTwoAlarmCheck');
	End();
NumberTwoAlarmCheck:
	Log("Checks if alarm two is sounded");
	Sleep(3.0000000);
	CheckAlertLevel(1, 'CommTwoAlarmCheck');
	Jump('NumberTwoAlarmCheck');
	End();
CommTwoAlarmCheck:
	Log("Launches alarm comm two.");
	PopUpMessage("Localization\\P_07_UNhq", "P_07_UNhq_BaseAlert", "POPUPMESSAGE_0003", false, true);
	Jump('NumberThreeAlarmCheck');
	End();
NumberThreeAlarmCheck:
	Log("Checks if alarm three is sounded");
	Sleep(3.0000000);
	CheckAlertLevel(2, 'CommThreeAlarmCheck');
	Jump('NumberThreeAlarmCheck');
	End();
CommThreeAlarmCheck:
	Log("Launches alarm comm three.");
	PopUpMessage("Localization\\P_07_UNhq", "P_07_UNhq_BaseAlert", "POPUPMESSAGE_0004", false, true);
	Jump('NumberFourAlarmCheck');
	End();
NumberFourAlarmCheck:
	Log("Checks if alarm four is sounded");
	Sleep(3.0000000);
	CheckAlertLevel(3, 'CommFourAlarmCheck');
	Jump('NumberFourAlarmCheck');
	End();
CommFourAlarmCheck:
	Log("Launches alarm comm four.");
	PopUpMessage("Localization\\P_07_UNhq", "P_07_UNhq_BaseAlert", "POPUPMESSAGE_0005", false, true);
	Jump('TheEnd');
	End();
TheEnd:
	Log("");
	Sleep(3.0000000);
	SendPatternEvent('P_07_UNhq_NOalarm', 'NOalarm');
	End();
Base:
	Log("");
	Jump('CommFourAlarmCheck');
	End();
PEDEnd:
	End();
}
