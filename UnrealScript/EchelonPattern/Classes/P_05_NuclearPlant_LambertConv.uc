//=============================================================================
// P_05_NuclearPlant_LambertConv
//=============================================================================
class P_05_NuclearPlant_LambertConv extends EPattern;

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
COM_55_010_02_Warehouse:
	Log("Triggered if they get close to the security doors before opening them");
	BeginConversation(TR_HEADQUARTER, 1, , , , , , , , , 1, , , , , true, false);
	Speech(Localize("P_05_NuclearPlant_LambertConv", "Speech_0002L", "Localization\\P_05_NuclearPlant"), Sound'SCX_DL_Silences.Play_Silence_09s', 1, 0, , 0.0000000, false);
	SendUnrealEvent('DeactiveLambertWareHouse', 'Deactivate');
	EndConversation(false);
	End();
EliminateVolLambPompa:
	Log("");
	SendUnrealEvent('RedBulb', 'Deactivate');
	SendUnrealEvent('Green', 'Activate');
	SendUnrealEvent('BadAssDoorB', 'Activate');
	SendUnrealEvent('DeactiveLambertWareHouse', 'Deactivate');
	End();
MoverControl:
	Log("");
	SendUnrealEvent('controlMover', 'Activate');
	End();
COM_55_010_04:
	Log("Triggered in the Pipes Room");
	BeginConversation(TR_HEADQUARTER, 1, , , , , , , , , 1, , , , , true, false);
	Speech(Localize("P_05_NuclearPlant_LambertConv", "Speech_0004L", "Localization\\P_05_NuclearPlant"), Sound'SCX_DL_Silences.Play_Silence_09s', 1, 0, , 0.0000000, false);
	EndConversation(false);
	AddNote("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_LambertConv", "Note_0009L");
	End();
COM_55_010_05:
	Log("Triggered when player is on the stairs to the turbine room");
	BeginConversation(TR_HEADQUARTER, 1, , , , , , , , , 1, , , , , true, false);
	Speech(Localize("P_05_NuclearPlant_LambertConv", "Speech_0005L", "Localization\\P_05_NuclearPlant"), Sound'SCX_DL_Silences.Play_Silence_09s', 1, 0, , 0.0000000, false);
	EndConversation(false);
	AddNote("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_LambertConv", "Note_0010L");
	End();
COM_55_010_07:
	Log("Triggered when players are on the footbridge outside the Lab.");
	BeginConversation(TR_HEADQUARTER, 1, , , , , , , , , 1, , , , , true, false);
	Speech(Localize("P_05_NuclearPlant_LambertConv", "Speech_0007L", "Localization\\P_05_NuclearPlant"), Sound'SCX_DL_Silences.Play_Silence_11s', 1, 0, , 0.0000000, false);
	AddNote("Localization\\P_05_NuclearPlant", "P_05_NuclearPlant_LambertConv", "Note_0012L");
	EndConversation(false);
	End();
COM_55_010_08:
	Log("Triggered when they access the archives. Completes OBJ_55_P_20");
	BeginConversation(TR_HEADQUARTER, 1, , , , , , , , , 1, , , , , true, false);
	Speech(Localize("P_05_NuclearPlant_LambertConv", "Speech_0008L", "Localization\\P_05_NuclearPlant"), Sound'SCX_DL_Silences.Play_Silence_11s', 1, 0, , 0.0000000, false);
	EndConversation(false);
	End();
ActivationDamage:
	Log("Lift damage");
	SendUnrealEvent('EmitterAttivo', 'Activate');
	SendUnrealEvent('Damage', 'Activate');
	Sleep(1.0000000);
	SendUnrealEvent('Damage', 'Deactivate');
	Sleep(2.0000000);
	BeginConversation(TR_HEADQUARTER, 1, , , , , , , , , , , , , , true, false);
	Speech(Localize("P_05_NuclearPlant_LambertConv", "Speech_0011L", "Localization\\P_05_NuclearPlant"), Sound'SCX_DL_Silences.Play_Silence_11s', 1, 0, , 0.0000000, false);
	EndConversation(false);
	End();
COM_55_010_10:
	Log("Wrong Way");
	BeginConversation(TR_HEADQUARTER, 1, , , , , , , , , , , , , , true, false);
	Speech(Localize("P_05_NuclearPlant_LambertConv", "Speech_0013L", "Localization\\P_05_NuclearPlant"), Sound'SCX_DL_Silences.Play_Silence_11s', 1, 0, , 0.0000000, false);
	EndConversation(false);
	End();
PEDEnd:
	End();
}
