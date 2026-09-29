class EFlashGrenade extends EInventoryItem
	config(SplinterCell3Settings)
    native;

#exec OBJ LOAD FILE=..\Sounds\FisherEquipement.uax

var() config float	FlashMinRadius,		// Will be flashed fFlashMinTime within this radius, independent from view angle
					FlashMinAngle,		// Checked against view angle
					FlashMinTime,		// Min time to be flashed with FlashMinRadius
					FlashMaxTime;		// Max Time if within FlashMinRadius and FlashMinAngle

state s_Flying
{
	function BeginState()
	{
		Super.BeginState();

		// No pickup once thrown
		bPickable = false;

		SetTimer(ExplosionComponent.ExplodeTimer, false);
		Level.AddTotals(GST_numThrowFlashGrenade, 1);
	}

	function Timer()
	{
		// destroy will call the explosion and related damage stuff
		DestroyObject();

		//Special case for Flash Grenade - Cuz it's masking but it should make noise when exploding.
		MakeNoise( 1000.0f, AI_HEAR_EXPLOSION, Location, self );
	}
}

function Select( EInventory Inv )
{
	Super.Select(Inv);
	EPlayerController(Controller).ePawn.PlaySound(Sound'Interface.Play_FisherEquipFragGrenade', SLOT_Interface);
}

cpptext
{
	virtual void ExplosionEffect( AActor *actor, const FLOAT &fDistance, const FVector &incomingDir );
}

defaultproperties
{
    ItemName="FlashGrenade"
    PackQuantity=2
    bShareable=true
    BounceNoiseAttenuation=0.6000000
    bDamageable=true
    Begin Object Class=ExplosionComponent Name=ExplosionComponent10
        explosionClass=Class'EchelonEffect.XExplosionFlash'
        DamageType=DM_Stun
        Damage=0.000000
        MinRadius=100.000000
        MaxRadius=600.000000
        Momentum=0
        ExplodeTimer=3.000000
        WaterExplosionSound=Sound'SCX_Explosif.Play_Sfx_FlashBang_Water_1'
        ExplosionSound=Sound'FisherEquipement.Play_random_Sfx_FlashBang'
        MaskingType=SM_LargeMasking
    End Object
    ExplosionComponent=ExplosionComponent'EchelonIngredient.ExplosionComponent10'
    BounceSound=Sound'SCX_ThrowObject.Play_random_Sfx_GazGrenade_Imp'
    HitNoiseRadius=750.0000000
    bIsProjectile=true
    StaticMesh=StaticMesh'Ingredients_obj.Equipment_SAM.GrenadeFlashbang_SAM'
    SoundRadiusSaturation=600.0000000
    SoundRadiusInaudible=1200.0000000
    SoundRadiusTransitLinear=1150.0000000
    CollisionRadius=4.0000000
    CollisionHeight=2.5000000
    Mass=25.0000000
}