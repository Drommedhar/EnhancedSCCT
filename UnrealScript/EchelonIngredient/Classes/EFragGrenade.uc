class EFragGrenade extends EInventoryItem
    native;

#exec OBJ LOAD FILE=..\Sounds\Interface.uax
#exec OBJ LOAD FILE=..\Sounds\SCX_Explosif.uax

state s_Flying
{
	function BeginState()
	{
		Super.BeginState();

		Level.AddTotals(GST_numThrowFragGrenade, 1);

		// No pickup once thrown
		bPickable = false;

		SetTimer(ExplosionComponent.ExplodeTimer, false);
	}
	
	function HitWall(vector HitNormal, actor Wall)
	{
		if(Instigator.bIsPlayerPawn)
			MakeNoise(800.0f, AI_HEAR_GRENADE,Location,self);
	}

	function Timer()
	{
		// destroy will call the explosion and related damage stuff
		DestroyObject();
	}
}

function Select( EInventory Inv )
{
	Super.Select(Inv);
	EPlayerController(Controller).ePawn.PlaySound(Sound'Interface.Play_FisherEquipFragGrenade', SLOT_Interface);
}

defaultproperties
{
    ItemName="FragGrenade"
    PackQuantity=2
    bShareable=true
    BounceNoiseAttenuation=0.6000000
    bDamageable=true
    Begin Object Class=ExplosionComponent Name=ExplosionComponent9
        DamageType=DM_Crush
        MinRadius=300.000000
        MaxRadius=400.000000
        ExplodeTimer=2.600000
        WaterExplosionSound=Sound'SCX_Explosif.Play_Sfx_Grenade_Imp_Water_1'
        ExplosionSound=Sound'SCX_Explosif.Play_Switch_GrenadeExplo'
        LFEEffectSound=Sound'SCX_Explosif.Play_Switch_GrenadeLFE'
        NbWaveBlastObjects=2
        WaveBlastSoundL=Sound'SCX_Explosif.Play_Switch_GrenadeFrag_L'
        WaveBlastSoundR=Sound'SCX_Explosif.Play_Switch_GrenadeFrag_R'
        WaveBlastimpactSoundL=Sound'SCX_Explosif.Play_Switch_GrenadeDebris_L'
        WaveBlastimpactSoundR=Sound'SCX_Explosif.Play_Switch_GrenadeDebris_R'
        FragmentationAngle=4.000000
        FragmentationSpeed=500.000000
        WaveBlastDistance=2000.000000
    End Object
    ExplosionComponent=ExplosionComponent'EchelonIngredient.ExplosionComponent9'
    BounceSound=Sound'SCX_ThrowObject.Play_random_Sfx_Grenade_Imp'
    HitNoiseRadius=750.0000000
    bIsProjectile=true
    StaticMesh=StaticMesh'Ingredients_obj.Equipment_SAM.GrenadeHE_SAM'
    SoundRadiusSaturation=3000.0000000
    SoundRadiusInaudible=5000.0000000
    SoundRadiusTransitLinear=4900.0000000
    CollisionRadius=4.0000000
    CollisionHeight=2.0000000
    Mass=25.0000000
}