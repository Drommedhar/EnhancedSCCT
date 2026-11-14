class EElectroChromaticGlass extends EGlass
	native;

var(Glass)	float						TransitionTime;
var			bool						bOpaque;
var			EElectroChromaticTrigger	ElectroTrigger;

native(1043) final latent function SwitchState();

// Malfunction does nothing for this object
function Malfunction();
// No visual effect when OCPed/Jammed
function OCPEffect(vector pos);

function TakeDamage(int Damage, Pawn EventInstigator, vector HitLocation, vector HitNormal, vector Momentum, EDamageType DamageType, optional int PillTag)
{
	Super.TakeDamage(Damage, EventInstigator, HitLocation, HitNormal, Momentum, DamageType, PillTag);

	if (DamageType == DM_Electrostatic)
		Trigger(EventInstigator, EventInstigator, 'Toggle');
}

auto state() s_Opaque
{
	function Trigger(actor Other, pawn EventInstigator, optional  Name EventID)
	{
		Super.Trigger(Other, EventInstigator, EventID);
		SendPattern(GOEV_Trigger, EventInstigator); //E3_PATCH

		//AI Changed Actor
		if (EventInstigator.bIsPlayerPawn)
		{
			if (ChangeType ==  AI_CHANGED_DEVICE_OFF)
			{
				RemoveChangedActor();
			}
			else if (ChangeType == AI_NONE)
			{
				ChangeType = AI_CHANGED_DEVICE_ON;
				AddChangedActor();
			}
		}

		if (EventID == 'Toggle' || EventID == 'Activate' || EventID == 'AlarmID' || EventID == 'TriggedByAI')
			GotoState('s_Translucent', 'FromOpaque');
	}

FromTranslucent:
	bOpaque = true;
	SwitchState();
Begin:
	bOpaque = true;
	bEEVActive = true;
	ColFlagNPCVision = ECF_Block;
	ColFlagEEV = ECF_Block;
}

state() s_Translucent
{
	function Trigger(actor Other, pawn EventInstigator, optional  Name EventID)
	{
		Super.Trigger(Other, EventInstigator, EventID);
		SendPattern(GOEV_Trigger, EventInstigator); //E3_PATCH

		//AI Changed Actor
		if (EventInstigator.bIsPlayerPawn)
		{
			if (ChangeType ==  AI_CHANGED_DEVICE_ON)
			{
				RemoveChangedActor();
			}
			else if (ChangeType == AI_NONE)
			{
				ChangeType = AI_CHANGED_DEVICE_OFF;
				AddChangedActor();
			}
		}

		if (EventID == 'Toggle' || EventID == 'Deactivate')
			GotoState('s_Opaque', 'FromTranslucent');
	}

FromOpaque:
	bOpaque = false;
	SwitchState();
Begin:
	bOpaque = false;
	//bEEVActive = false;
	ColFlagNPCVision = ECF_None;
	ColFlagEEV = ECF_None;
}

event SetDefaults()
{
	Super.SetDefaults();
	if (StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("05_Displace_Obj.Structure_INT.ChromaWindow_DPL", class'StaticMesh')));
}

cpptext
{
	void    execPollSwitchState( FFrame& Stack, RESULT_DECL );
	virtual void PushMaterialState();
	virtual void PopMaterialState();
}

defaultproperties
{
    TransitionTime=1.000000
    bEEVActive=True
    bElectricObject=True
    bIgnoreOCP=False
    bDamageable=False
    SpawnableObjects(0)=(SpawnAlwaysOn=False,SpawnClass=Class'EchelonEffect.XGlassParticle',SpawnOnImpact=False,SpawnOffset=(X=0.000000,Y=0.000000,Z=0.000000),SpawnAtDamagePercent=100.000000,TriggerableActor=None,TriggerableParticleIdx=0)
    Begin Object Class=ActionComponent Name=ActionComponent7
        Anim="CWinStNmFd2"
        OffsetLoc=(X=0.000000,Y=-40.000000,Z=0.000000)
        Rot=(X=0.000000,Y=1.000000,Z=0.000000)
        NbTriggerLeft=-1
        mirror=True
    End Object
    ActionComponent=ActionComponent'EchelonIngredient.ActionComponent7'
    ColFlagNPC=ECF_Block
    ColFlagNPCShot=ECF_Block
    ColFlagNPCVision=ECF_Block
}
