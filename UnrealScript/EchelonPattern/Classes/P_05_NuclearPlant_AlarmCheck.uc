//=============================================================================
// P_05_NuclearPlant_AlarmCheck
//=============================================================================
class P_05_NuclearPlant_AlarmCheck extends EPattern;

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
	Log("This pattern handles all alarm checking");
NumberOneAlarmCheck:
	Log("Checks if alarm one is sounded");
	Sleep(3.0000000);
	CheckAlertLevel(0, 'CommOneAlarmCheck');
	Jump('NumberOneAlarmCheck');
	End();
CommOneAlarmCheck:
	Log("Launches alarm comm one.");
	PopUpMessage("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_AlarmCheck", "POPUPMESSAGE_0001", false, false);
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
	PopUpMessage("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_AlarmCheck", "POPUPMESSAGE_0002", false, false);
	AddNote("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_AlarmCheck", "Note_0005L");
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
	PopUpMessage("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_AlarmCheck", "POPUPMESSAGE_0003", false, false);
	AddNote("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_AlarmCheck", "Note_0006L");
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
	PopUpMessage("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_AlarmCheck", "POPUPMESSAGE_0004", false, false);
	AddNote("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_AlarmCheck", "Note_0007L");
	End();
TheEnd:
	End();
PEDEnd:
	End();
}
