class EFlashLight extends EGameplayObject
	native;

var EDynamicLight			light;
var Texture					lightSpotMaterial;
var Emitter					ConeFlashlight;
var() class<Emitter>		ConeFlashlightClass;

native(3464) final function bool IsLightOn();
native(3465) final function ToggleLight( bool bOn );

function HitWall( vector HitNormal, actor HitWall )
{
	Super.HitWall(HitNormal, HitWall);
	ToggleLight(false);
}

function rotator GetStillRotation( vector HitNormal )
{
	return FindSlopeRotation(HitNormal, Rotation);
}

//------------------------------------------------------------------------
// Description		
//		Send to object when stopped moving (PHYS_None)
//------------------------------------------------------------------------
function StoppedMoving()
{
	Super.StoppedMoving();
	//This will make object disappear once not in view of player
	//If light is on, it`s a flashlight part of a scripted pattern ex.: Bathhouse
	//We don`t want it to dissappear once not rendered anymore. 
	if(!IsLightOn())
		GoToState('s_Dying');
}

cpptext
{
	// AActor
	virtual void PostBeginPlay();
	virtual void PostScriptDestroyed();

	void ToggleLight( UBOOL bOn );
	UBOOL IsOn();
	UBOOL Tick( FLOAT DeltaTime, enum ELevelTick TickType );

	virtual UBOOL CollectStaticMeshes(TArray<UStaticMesh*> &, const FZoneBits *_zonebits);
	virtual INT IsBlockedBy( const AActor* Other, DWORD TraceFlags ) const;
}

defaultproperties
{
    lightSpotMaterial=Texture'Ingredients_Tex.Flashlight.Flashlight_SpotTex'
    ConeFlashlightClass=Class'EchelonEffect.XConeFlashlight'
    bElectricObject=true
    BounceNoiseAttenuation=0.0000000
    bUseCollision=false
    bIsStreamable=false
    StaticMesh=StaticMesh'Ingredients_obj.Flashlight.Flashlight'
    CollisionRadius=2.0000000
    CollisionHeight=2.0000000
}