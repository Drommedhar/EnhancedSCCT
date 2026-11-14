//=============================================================================
// P_05_NuclearPlant_OBJ
//=============================================================================
class P_05_NuclearPlant_OBJ extends EPattern;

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
PrimaryOBJ01:
	Log("Discover if Kim can attack again");
	SendPatternEvent('P_05_NuclearPlant_AlarmCheck', 'NumberOneAlarmCheck');
	SendUnrealEvent('InsertionSpotLight', 'Activate');
	SendUnrealEvent('Green', 'Deactivate');
	AddObjectiveToMission("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_OBJ", "Objective_0015", "OBJ_55_O_10", PSOT_Opportunity, 2, PSOT_Objective_Everyone, 0.0000000, 1, "Objective_0016");
	AddObjectiveToMission("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_OBJ", "Objective_0003", "OBJ_55_P_10", PSOT_Secondary, 8, PSOT_Objective_Everyone, 0.0000000, 9, "Objective_0004");
	AddObjectiveToMission("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_OBJ", "Objective_0020", "OBJ_55_P_20", PSOT_Primary, 90, PSOT_Objective_Everyone, 0.0000000, 8, "Objective_0021");
	PopUpMessage("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_OBJ", "POPUPMESSAGE_0022", false, false);
	BeginConversation(TR_HEADQUARTER, 1, , , , , , , , , , , , , , true, false);
	Speech(Localize("P_05_NuclearPlant_OBJ", "Speech_0005L", "Localization\\P_05_NuclearPlant"), Sound'SCX_DL_Silences.Play_Silence_11s', 1, 0, , 0.0000000, false);
	EndConversation(false);
	End();
PrimaryOBJ02:
	Log("Second OBJ");
	RemoveObjectiveFromMission("OBJ_55_P_10", PSOS_Completed);
	BeginConversation(TR_HEADQUARTER, 1, , , , , , , , , , , , , , true, false);
	Speech(Localize("P_05_NuclearPlant_OBJ", "Speech_0008L", "Localization\\P_05_NuclearPlant"), Sound'SCX_DL_Silences.Play_Silence_11s', 1, 0, , 0.0000000, false);
	EndConversation(false);
	AddNote("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_OBJ", "Note_0026L");
	AddNote("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_OBJ", "Note_0027L");
	End();
PrimaryOBJ02Taken:
	Log("");
	RemoveObjectiveFromMission("OBJ_55_P_20", PSOS_Completed);
	BeginConversation(TR_HEADQUARTER, 1, , , , , , , , , , , , , , true, false);
	Speech(Localize("P_05_NuclearPlant_OBJ", "Speech_0014L", "Localization\\P_05_NuclearPlant"), Sound'SCX_DL_Silences.Play_Silence_11s', 1, 0, , 0.0000000, false);
	EndConversation(false);
	AddNote("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_OBJ", "Note_0028L");
	AddObjectiveToMission("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_OBJ", "Objective_0012", "MissionCompleted", PSOT_Primary, 0, PSOT_Objective_Everyone, 0.0000000, 7, "Objective_0013");
	SendUnrealEvent('MissionComplete', 'Activate');
	PopUpMessage("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_OBJ", "POPUPMESSAGE_0019", false, false);
	End();
missionCompleted:
	Log("");
	RemoveObjectiveFromMission("MissionCompleted", PSOS_Completed);
	EndMission(true, 0);
	End();
OpportubityOBJTaken:
	Log("Blue Print");
	RemoveObjectiveFromMission("OBJ_55_O_10", PSOS_Completed);
	BeginConversation(TR_HEADQUARTER, 1, , , , , , , , , , , , , , true, false);
	Speech(Localize("P_05_NuclearPlant_OBJ", "Speech_0023L", "Localization\\P_05_NuclearPlant"), Sound'SCX_DL_Silences.Play_Silence_11s', 1, 0, , 0.0000000, false);
	EndConversation(false);
	AddNote("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_OBJ", "Note_0024L");
	AddNote("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_OBJ", "Note_0025L");
	SendUnrealEvent('AfterBlueprintsTaken', 'Activate');
	End();
PEDEnd:
	End();
}
