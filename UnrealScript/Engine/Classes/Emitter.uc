//=============================================================================
// Emitter: An Unreal Emitter Actor.
//=============================================================================
class Emitter extends Actor
	hideCategories(EchelonModifier, Havok, Interaction, LightList, Sound, Surface)
	native
	placeable;

#exec Texture Import File=Textures\S_Emitter.pcx  Name=S_Emitter Mips=Off MASKED=1 NOCONSOLE


var ()	export	editinline	array<ParticleEmitter>	Emitters;
var	transient		ParticleEmitter	CurrentRenderingEmitter;
var		(Display)	Light			PerPixelLightsList[4];
var		(Display)	bool			bDisablePerPixelLights;
var		()			byte			NoLightBrightness;

var		(Global)	bool			AutoDestroy;
var		(Global)	bool			AutoReset;
var		(Global)	bool			DisableFogging;
var		(Global)	rangevector		GlobalOffsetRange;
var		(Global)	range			TimeTillResetRange;

var bool bUsePointLuminosity;
var float InitialPointLuminosity;
var bool bDynamicallySpawned;

var	transient		int					Initialized;
var	notextexport	box					BoundingBox;
var	notextexport	float				EmitterRadius;
var	notextexport	float				EmitterHeight;
var	notextexport	bool				ActorForcesEnabled;
var	notextexport	vector				GlobalOffset;
var	notextexport	float				TimeTillReset;
var	notextexport	bool				UseParticleProjectors;
var	notextexport	bool				DeleteParticleEmitters;
var	(Multiplayer)	bool				bUseSynchedRand;

// shutdown the emitter and make it auto-destroy when the last active particle dies.
native function Kill();
native function Reset();

function PostBeginPlay()
{
	local int i;
	for (i = 0; i < Emitters.Length; i++)
	{
		if (Emitters[i] != None)
		{
			Emitters[i].InitialTimeRange.Min = Min(Emitters[i].InitialTimeRange.Min, Emitters[i].LifetimeRange.Min);
			Emitters[i].InitialTimeRange.Max = Min(Emitters[i].InitialTimeRange.Max, Emitters[i].LifetimeRange.Max);
		}
	}

	Super.PostBeginPlay();
}

function Trigger(Actor Other, Pawn EventInstigator, optional Name EventID)
{
	local int i;
	for (i = 0; i < Emitters.Length; i++)
	{
		if (Emitters[i] != None)
		{
			if (EventID == 'Toggle')
			{
				Emitters[i].RespawnDeadParticles = !Emitters[i].RespawnDeadParticles;
				Emitters[i].AutoReset = Emitters[i].RespawnDeadParticles;
				Emitters[i].AutoDestroy = Emitters[i].RespawnDeadParticles;
			}
			else
				Emitters[i].Disabled = !Emitters[i].Disabled;
		}
	}
}

defaultproperties
{
    NoLightBrightness=255
    AutoDestroy=True
    InitialPointLuminosity=255.000000
    bUnlit=True
    DrawType=DT_Particle
    LightingSet=LGS_Particles
    Texture=Texture'Engine.S_Emitter'
    Style=STY_Particle
}
