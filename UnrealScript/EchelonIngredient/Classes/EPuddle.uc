class EPuddle extends Actor
	placeable
	native;

var() array<Actor>	MoreElectrocuted;
var() EPuddle		LinkedPuddle;

// additional graphics properties
var(Display) editinlineuse Texture Environment;
var(Display) byte EnvironmentBrightness;
var(Display) byte HDRBrightness;


native(2200) final function PuddleDamage( int Damage, Pawn EventInstigator, vector HitLocation, vector HitNormal, vector Momentum, EDamageType DamageType, optional int PillTag );

function TakeDamage( int Damage, Pawn EventInstigator, vector HitLocation, vector HitNormal, vector Momentum, EDamageType DamageType, optional int PillTag )
{
	Super.TakeDamage(Damage, EventInstigator, HitLocation, HitNormal, Momentum, DamageType, PillTag);
	PuddleDamage(Damage, EventInstigator, HitLocation, HitNormal, Momentum, DamageType, PillTag);
}

cpptext
{
#ifndef RETAIL
	virtual void RenderDebug(FLevelSceneNode* SceneNode, FRenderInterface* RI);
#endif
	void PuddleDamage( AEPuddle *caller, const INT &damage, APawn *eventInstigator, 
					   const FVector &hitLocation, const FVector &hitNormal, const FVector &momentum,
					   const EDamageType &DamageType, const INT &pillTag );

	// additional graphics properties
	virtual UBOOL hasAltEnvironmentMap() const	{return Environment!=NULL;}
	virtual UTexture *getAltEnvironmentMap() {return Environment;}
	virtual float GetEnvironmentBrightness() const  {return float(EnvironmentBrightness)/255.0f;}
	virtual float GetHDRBrightness() const          {return float(HDRBrightness)/64.0f;}
}

event SetDefaults()
{
	if(StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("SFX_Obj.Embers.Embers_Fire", class'StaticMesh')));
}

defaultproperties
{
    EnvironmentBrightness=255
    HDRBrightness=64
    bUseCollision=True
    DrawType=DT_StaticMesh
    CollisionRadius=100.000000
    CollisionHeight=5.000000
    ColFlagPlayer=ECF_Detect
    ColFlagNPC=ECF_Detect
    ColFlagProj=ECF_Block
}
