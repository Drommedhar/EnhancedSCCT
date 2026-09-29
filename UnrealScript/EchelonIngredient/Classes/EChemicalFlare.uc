class EChemicalFlare extends EInventoryItem;

var EDynamicLight	Light;
var float			GlowTime;
var float			ScaleGlow;
var bool			Used;

function TakeDamage( int Damage, Pawn EventInstigator, vector HitLocation, vector HitNormal, vector Momentum, EDamageType DamageType, optional int PillTag )
{
	EndEvent();
	Super.TakeDamage(Damage, EventInstigator, HitLocation, HitNormal, Momentum, DamageType, PillTag);
}

function bool NotifyPickup( Controller Instigator )
{
	// Try destroying Flarelight upon pickup if it exists
	EndEvent();
	return Super.NotifyPickup(Instigator);
}

function EndEvent()
{
	if( !Used )
		return;

	if(Owner!=None)
		EAIController(Owner).NotifyFlareLightOut();

	ObjectState = EObjectState_Off;
	GlowTime = 0;
	ScaleGlow = 0;
	Light.LightType = LT_None;
}

function Tick( float DeltaTime )
{
	Super.Tick(DeltaTime);

	if( !Used || GlowTime <= 0 )
		return;

	GlowTime -= DeltaTime;
	Light.Region.Zone.SetDynamicPermeating();

	// Last second is fading the light/glow
	if( GlowTime > 1 )
		return;

	ScaleGlow -= DeltaTime;
	Light.LightBrightness = ScaleGlow * Light.default.LightBrightness;

	if( ScaleGlow <= 0 )
	{
		EndEvent();
		//GotoState('s_Dying');
	}
}

state s_Selected
{
	function Use()
	{
		Super.Use();

		if( Used )
			return;

		Used = true;
		ObjectState = EObjectState_default;

		Light = spawn(class'EDynamicLight', self);
		Light.SetBase(self);
		Light.setRelativeLocation(Vect(20,0,20));
		Light.DiffuseRadius = 400;
		Light.bForceLightInclusion = true;
		Light.LightBrightness = 64;
		Light.LightHue = 28;
		Light.LightSaturation = 150;
	}
}

state s_Inventory
{
	function BeginState()
	{
		if(AttachmentBone=='')
		{
			// Make sure to kill light if it's not thrown
			EndEvent();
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

event SetDefaults()
{
	if(StaticMesh == None || StaticMesh.Name == 'g_o')
		SetStaticMesh(StaticMesh(DynamicLoadObject("Ingredients_obj.ChemicalFlare.SCX_ChemicalFlare", class'StaticMesh')));
}

defaultproperties
{
    GlowTime=30.000000
    ScaleGlow=1.000000
    ItemName="ChemicalFlare"
    bPickable=False
    HitNoiseRadius=500.000000
    bIsProjectile=True
    ObjectState=EObjectState_off
    CollisionRadius=1.000000
    CollisionHeight=1.000000
    HeatIntensity=0.800000
    Mass=5.000000
}
