class EC4 extends EPlaceableCharge
	placeable;

var()(Special) array<EGameplayObject>	C4Affectee;

function Trigger( Actor Other, Pawn EventInstigator, optional name EventID )
{
	Super.Trigger(Other, EventInstigator, EventID);
	if( EventID == 'Activate' )
		DestroyObject();
}

function Destructed()
{
	local int i;
	for( i=0; i<C4Affectee.Length; i++ )
	{
		C4Affectee[i].bDamageable = true;
		C4Affectee[i].DestroyObject();
	}

	Super.Destructed();
}

defaultproperties
{
    Begin Object Class=ExplosionComponent Name=ExplosionComponent13
        explosionClass=Class'EchelonEffect.XExplosionC4'
        Damage=100000.000000
        MinRadius=500.000000
        MaxRadius=700.000000
        Momentum=2000
        ExplodeTimer=8.000000
        ExplosionSound=Sound'SCX_Explosif.Play_Switch_WallMineExplo'
        LFEEffectSound=Sound'SCX_Explosif.Play_SfX_WallMineLFE'
        NbWaveBlastObjects=2
        WaveBlastSoundL=Sound'SCX_Explosif.Play_Sfx_WallMineFrag_L'
        WaveBlastSoundR=Sound'SCX_Explosif.Play_Sfx_WallMineFrag_R'
        WaveBlastimpactSoundL=Sound'SCX_Explosif.Play_Switch_GrenadeDebris_L'
        WaveBlastimpactSoundR=Sound'SCX_Explosif.Play_Switch_GrenadeDebris_R'
        FragmentationAngle=4.000000
        FragmentationSpeed=500.000000
        WaveBlastDistance=2000.000000
    End Object
    ExplosionComponent=ExplosionComponent'EchelonIngredient.ExplosionComponent13'
    StaticMesh=StaticMesh'Ingredients_obj.Equipment_SAM.C6_SAM'
}