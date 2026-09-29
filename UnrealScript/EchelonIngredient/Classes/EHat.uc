class EHat extends EAccessory;

#exec OBJ LOAD FILE=..\Sounds\SCx_GunCommon.uax
#exec OBJ LOAD FILE=..\Sounds\SCX_ThrowObject.uax

var bool BounceSet;

function PostBeginPlay()
{
	Super.PostBeginPlay();
	BounceSet = false;
}

function Tick( float Delta )
{
	Super.Tick( Delta );

	if ( StaticMesh.name == 'g_o' || BounceSet )
		return;

	if( StaticMesh.name == 'USMarine_Helmet_Soldier' || StaticMesh.name == 'Helmet_Bank_Elite' 
		|| StaticMesh.name == 'Helmet_Bank_Soldier'
		|| StaticMesh.name == 'NG_Soldier_A_Helmet'
		|| StaticMesh.name == 'Helmet_Disp_Soldier'
		|| StaticMesh.name == 'Helmet_Displace_Elite'
		|| StaticMesh.name == 'Helmet_NKSoldier'
		|| StaticMesh.name == 'Helmet_SKSoldier'
		|| StaticMesh.name == 'USpilot_Helmet'
		|| StaticMesh.name == 'NK_EliteA_Helmet' 
		|| StaticMesh.name == 'Jap_Elite_A_Mask'
		|| StaticMesh.name == 'Jap_SDF_Helmet' 
		|| StaticMesh.name == 'PV_Helmet' )
	{
		BounceSound=Sound'SCX_ThrowObject.Play_random_Sfx_MotoHelmet_Imp';
	}
	else
	{
		BounceSound=None;
	}

	BounceSet = true;
}

function TakeDamage( int Damage, Pawn EventInstigator, vector HitLocation, vector HitNormal, vector Momentum, EDamageType DamageType, optional int PillTag )
{
	// Play sound
	if( DamageType == DM_None && BounceSound != None )
	{
		PlaySound( Sound'SCx_GunCommon.Play_Sfx_Bul_Hit_Helmet', SLOT_SFX );
	}

	// if snipped, transfer damage to wearer
	if(	Base != None &&
		Base.bIsNPCPawn &&
		Damage > 1000 &&
		DamageType == DM_None)
		Base.TakeDamage(Damage, EventInstigator, HitLocation, HitNormal, Momentum, DamageType, 1);

	Super.TakeDamage(Damage, EventInstigator, HitLocation, HitNormal, Momentum, DamageType, PillTag);
}

defaultproperties
{
    bCheckSum=False
    CollisionRadius=10.000000
    CollisionHeight=15.000000
    ColFlagProj=ECF_None
    HeatOpacity=0.200000
    Begin Object Class=EHkRigidBody Name=EHkRigidBodyHat
        hkShapeType=HST_Convex
    End Object
    HavokData=EHkRigidBody'EchelonIngredient.EHkRigidBodyHat'
}
