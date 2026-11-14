//=============================================================================
// P_05_NuclearPlant_StopFun
//=============================================================================
class P_05_NuclearPlant_StopFun extends EPattern;

#exec OBJ LOAD FILE=..\Sounds\SCX_Machine.uax
#exec OBJ LOAD FILE=..\Sounds\Coop_ChemB_Sfx.uax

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
	local Actor A;

	super.InitPattern();
	foreach DynamicActors(Class'Engine.Pawn', P)
	{
	}
	foreach AllActors(Class'Engine.Actor', A)
	{
		if (A.Name == 'EShaftFan3')
		{
			SoundActors[0] = A;
		}
		if (A.Name == 'EShaftFan0')
		{
			SoundActors[1] = A;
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
Ventilation:
	Log("");
	SendUnrealEvent('EFireVolume', 'Deactivate');
	SendUnrealEvent('Fan1', 'Deactivate');
	SoundActors[0].PlaySound(Sound'SCX_Machine.Play_Sfx_BottleMachine_Off_1', SLOT_SFX);
	SendUnrealEvent('Fan2', 'Deactivate');
	SendUnrealEvent('Fan3', 'Deactivate');
	SoundActors[1].PlaySound(Sound'Coop_ChemB_Sfx.Play_Sfx_C03_MachRm_Stp', SLOT_SFX);
	SendUnrealEvent('Fan4', 'Deactivate');
	End();
PEDEnd:
	End();
}
