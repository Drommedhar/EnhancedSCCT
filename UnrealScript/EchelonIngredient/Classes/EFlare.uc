class EFlare extends EInventoryItem
	native;

var		float			LifeTime;
var		bool			BurnedUp;
var		Emitter			FlareEffect;
var		EFlareLight		FlareLight;

function PostBeginPlay()
{
	Super.PostBeginPlay();
	HeatIntensity = 0;
}

function bool NotifyPickup(Controller Instigator)
{
	// Try destroying FlareEffect upon pickup if it exists
	StopEffect();
	return Super.NotifyPickup(Instigator);
}

function PhysicsVolumeChange(PhysicsVolume NewVolume)
{
	if (NewVolume.IsA('EVolume') && EVolume(NewVolume).bLiquid)
		StopEffect();
}

function StopEffect()
{
	if (FlareEffect == None)
		return;

	FlareEffect.Kill();
	FlareEffect = None;

	HeatIntensity = 0.0f;
	PlaySound(Sound'FisherEquipement.Stop_FlareBurn', SLOT_SFX);
}

function Throw(Controller Thrower, vector ThrowVelocity)
{
	Super.Throw(Thrower, ThrowVelocity);

	if (FlareLight != None)
		FlareLight.SetTimer(LifeTime, false);
}

state s_Selected
{
	function Use()
	{
		if (BurnedUp)
			return;

		FlareEffect = spawn(class'EchelonEffect.XRedSignalFlare', self);
		FlareEffect.SetBase(self);
		FlareEffect.SetRelativeLocation(Vect(0, 0, 10));
		FlareEffect.SetRelativeRotation(Rot(0, 0, 0));

		FlareLight = spawn(class'EFlareLight', self);
		if (Level.bMultiplayerMap)
		{
			log("Flickered Flares temporarily disabled in multiplayer");
			FlareLight.LightType = LT_Steady;
		}
		FlareLight.setBase(self);
		FlareLight.setRelativeLocation(Vect(20, 0, 20));
		FlareLight.DiffuseRadius = 500;
		FlareLight.SpecularRadius = 300;

		HeatIntensity = default.HeatIntensity;
		BurnedUp = true;

		PlaySound(Sound'FisherEquipement.Play_FlareBurn', SLOT_SFX);
	}
}

state s_Inventory
{
	function BeginState()
	{
		if (AttachmentBone == '')
		{
			Super.BeginState();
		}
		else
		{
			//Dont do anything when flare goes into s_Inventory when it was already out.
			//Flare are only used by NPCs
			//example of Flare going back to inventory is when
			//NPC draws one-handed gun and gun becomes current item.
			//We don't want effect to stop and flare to become hidden or no collision
		}
	}
}

cpptext
{
	virtual EValidToActorReturn ValidToActor( AActor* actor, INT currentStep=0, INT* NextStep=NULL );
}

defaultproperties
{
    Lifetime=30.0000000
    ItemName="Flare"
    bPickable=False
    HitNoiseRadius=500.0000000
    bIsProjectile=True
    StaticMesh=StaticMesh'Ingredients_obj.Equipment_NPC.Flare_NPC'
    CollisionRadius=1.0000000
    CollisionHeight=1.0000000
    HeatIntensity=0.8000000
    Mass=5.0000000
}