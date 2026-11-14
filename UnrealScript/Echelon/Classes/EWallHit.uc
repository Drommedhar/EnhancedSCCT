class EWallHit extends Actor
	NoUniqueName
	native;

var Sound		SndBullet;
var Material	HitMaterial;
var float		dBValue;
var bool		UseOcc;

cpptext
{
	void PostScriptDestroyed();
	void Setup( const AActor *hit, UMaterial *material, const FVector &incidence, UBOOL bOcc = false );
}

defaultproperties
{
    SndBullet=Sound'SCX_Special.Play_BulletHit'
    bHidden=True
    bIgnoreStasis=True
    LifeSpan=0.1000000
    Texture=none
}