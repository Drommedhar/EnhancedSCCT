//=============================================================================
// P_07_UNhq_Objectives
//=============================================================================
class P_07_UNhq_Objectives extends EPattern;

#exec OBJ LOAD FILE=..\Sounds\SCX_DL_Silences.uax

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
unhqobj00:
	Log("main objectives");
	SendPatternEvent('P_07_UNhq_Startingmessage', 'Briefing');
	AddObjectiveToMission("Localization\\P_07_UNhq", "P_07_UNhq_Objectives", "Objective_0007", "OBJ_57_P_10", PSOT_Primary, 2, PSOT_Objective_Everyone, 0.0000000, 10, "Objective_0008");
	AddObjectiveToMission("Localization\\P_07_UNhq", "P_07_UNhq_Objectives", "Objective_0024", "OBJ_57_P_20", PSOT_Primary, 2, PSOT_Objective_Everyone, 0.0000000, 9, "Objective_0025");
	Sleep(1.0000000);
	PopUpMessage("Localization\\P_07_UNhq", "P_07_UNhq_Objectives", "POPUPMESSAGE_0043", false, true);
	AddNote("Localization\\P_07_UNhq", "P_07_UNhq_Objectives", "Note_0026L");
	AddNote("Localization\\P_07_UNhq", "P_07_UNhq_Objectives", "Note_0027L");
	AddNote("Localization\\P_07_UNhq", "P_07_UNhq_Objectives", "Note_0028L");
	End();
unhqobj00end:
	Log("main objectives taked and change");
	RemoveObjectiveFromMission("OBJ_57_P_10", PSOS_Completed);
	AddObjectiveToMission("Localization\\P_07_UNhq", "P_07_UNhq_Objectives", "Objective_0012", "OBJ_57_P_30", PSOT_Primary, 2, PSOT_Objective_Everyone, 0.0000000, 8, "Objective_0013");
	PopUpMessage("Localization\\P_07_UNhq", "P_07_UNhq_Objectives", "POPUPMESSAGE_0040", false, true);
	AddNote("Localization\\P_07_UNhq", "P_07_UNhq_Objectives", "Note_0029L");
	End();
unhqobjbigboss:
	Log("defeat colonel kim");
	SendPatternEvent('P_07_UNhq_BloodMessage', 'BloodMSG');
	AddObjectiveToMission("Localization\\P_07_UNhq", "P_07_UNhq_Objectives", "Objective_0016", "OBJ_57_P_40", PSOT_Primary, 4, PSOT_Objective_Everyone, 0.0000000, 7, "Objective_0017");
	PopUpMessage("Localization\\P_07_UNhq", "P_07_UNhq_Objectives", "POPUPMESSAGE_0041", false, true);
	End();
Beginbattle:
	Log("Begin battle");
	RemoveObjectiveFromMission("OBJ_57_P_30", PSOS_Completed);
	BeginConversation(TR_HEADQUARTER, 1, , , , , , , , , , , , , , true, false);
	Speech(Localize("P_07_UNhq_Objectives", "Speech_0030L", "Localization\\P_07_UNhq"), Sound'SCX_DL_Silences.Play_Silence_07s', 1, 0, , 0.0000000, false);
	EndConversation(false);
	End();
unhqobjbomb:
	Log("Defuse the bomb before it blows");
	BeginConversation(TR_HEADQUARTER, 1, , , , , , , , , , , , , , true, false);
	Speech(Localize("P_07_UNhq_Objectives", "Speech_0037L", "Localization\\P_07_UNhq"), Sound'SCX_DL_Silences.Play_Silence_13s', 1, 0, , 0.0000000, false);
	EndConversation(false);
	RemoveObjectiveFromMission("OBJ_57_P_20", PSOS_Completed);
	AddObjectiveToMission("Localization\\P_07_UNhq", "P_07_UNhq_Objectives", "Objective_0032", "OBJ_57_P_50", PSOT_Primary, 90, PSOT_Objective_Everyone, 0.0000000, 6, "Objective_0033");
	PopUpMessage("Localization\\P_07_UNhq", "P_07_UNhq_Objectives", "POPUPMESSAGE_0042", false, true);
	AddNote("Localization\\P_07_UNhq", "P_07_UNhq_Objectives", "Note_0034L");
	AddNote("Localization\\P_07_UNhq", "P_07_UNhq_Objectives", "Note_0035L");
	AddNote("Localization\\P_07_UNhq", "P_07_UNhq_Objectives", "Note_0036L");
	ChangeVariableValue(V07_UNhq(Level.VarObject).DoorsOpenTrigger, 1, PEDVMT_IncreaseBy);
	CheckVariables(V07_UNhq(Level.VarObject).DoorsOpenTrigger, PEDOT_Equal, 1, 'SkipOpenDoor');
	SendUnrealEvent('sesamo', 'Trigger');
SkipOpenDoor:
	End();
mainobjsuccess:
	Log("mainobjsuccess");
	RemoveObjectiveFromMission("OBJ_57_P_50", PSOS_Completed);
	End();
PEDEnd:
	End();
}
