class ESBChainActor extends ESBRopeActor native placeable;

#exec OBJ LOAD FILE=..\Sounds\SCX_SoundEvent.uax

var(SBChain) StaticMesh linkMesh;
var(SBChain) bool MakesAINoise;

event CollidedBy(Actor Instigator, optional vector HitLocation)
{
	Super.CollidedBy(Instigator, HitLocation);

	if ( Instigator.bIsPlayerPawn == true && VSize2D(Instigator.Velocity) > 100.0f )
	{
		if ( !IsPlaying(Sound'SCX_SoundEvent.Play_random_Sfx_Chaines') )	
			PlaySound( Sound'SCX_SoundEvent.Play_random_Sfx_Chaines', SLOT_SFXNoOcc );
	}

	if (MakesAINoise)
		MakeNoise( 500.0, AI_HEAR_OBJECT,Location,Instigator);
}

event TakeDamage( int Damage, Pawn EventInstigator, vector HitLocation, vector HitNormal, vector Momentum, EDamageType DamageType, optional int PillTag )
{
	Super.TakeDamage( Damage, EventInstigator, HitLocation, HitNormal, Momentum, DamageType, PillTag );
}

cpptext
{
	AESBChainActor() {}
	virtual void Build();
}

