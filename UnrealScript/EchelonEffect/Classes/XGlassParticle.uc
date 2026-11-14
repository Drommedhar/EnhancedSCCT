class XGlassParticle extends Emitter
	NoUniqueName;

//------------------------------------------------------------------------
// Description
//		Special treatment, since the mesh may vary, calculate size to spawn
//		particle in a real manner
//------------------------------------------------------------------------
function PostBeginPlay()
{
	local Vector min, max, box, local_velocity;
	local int i, minP;

	// Find glass size, inform particle to create real effect
	Owner.GetBoundingBox(min, max);
	// Max particles depending on glass surface
	box = max - min;

	for (i = 0; i < Emitters.Length; i++)
	{
		Emitters[i].StartLocationRange.X.Min = min.X;
		Emitters[i].StartLocationRange.X.Max = max.X;
		Emitters[i].StartLocationRange.Z.Min = min.Z;
		Emitters[i].StartLocationRange.Z.Max = max.Z;

		if (i == 0)
			minP = 25;
		else if (i == 1)
			minP = 10;
		else
			minP = 15;
		Emitters[i].MaxParticles	= Clamp(sqrt(((box.x * box.z) / 3)), minP, Emitters[i].MaxParticles);
		Emitters[i].Initialized		= false;
	}

	// Velocity from explosion
	if (Owner.Velocity != Vect(0, 0, 0))
	{
		local_velocity = ToLocalDir(Owner.Velocity);// / 10.f;
		Emitters[0].StartVelocityRange.X.Max = local_velocity.X;
		Emitters[0].StartVelocityRange.Y.Max = local_velocity.Y;
	}

	Super.PostBeginPlay();
}

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XGlassParticle_SpriteEmitter0
        Acceleration=(X=0.000000,Y=0.000000,Z=-500.000000)
        UseCollision=True
        DampingFactorRange=(X=(Min=0.300000,Max=0.300000),Y=(Min=0.300000,Max=0.300000),Z=(Min=0.300000,Max=0.300000))
        ColorMultiplierRange=(X=(Min=0.500000,Max=0.500000),Y=(Min=0.500000,Max=0.500000),Z=(Min=0.500000,Max=0.500000))
        LightingAttenuationFactor=0.000000
        FadeOutStartTime=1.000000
        FadeOut=True
        MaxParticles=100
        ResetAfterChange=True
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-100.000000,Max=100.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-50.000000,Max=50.000000))
        UseRotationFrom=PTRS_Actor
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.200000,Max=0.500000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        DampRotation=True
        RotationDampingFactorRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=-1.000000,Max=1.000000),Z=(Min=-1.000000,Max=1.000000))
        UseRegularSizeScale=False
        StartSizeRange=(X=(Min=2.000000,Max=5.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=3000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Fragment.GFX_Glass_Sprite_Brighten'
        LifetimeRange=(Min=1.000000,Max=2.500000)
        StartVelocityRange=(X=(Min=-20.000000,Max=20.000000),Y=(Min=-20.000000,Max=20.000000),Z=(Min=50.000000,Max=80.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XGlassParticle_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XGlassParticle_SpriteEmitter1
        Acceleration=(X=0.000000,Y=0.000000,Z=-50.000000)
        FadeOutStartTime=1.000000
        FadeOut=True
        FadeInEndTime=0.200000
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-10.000000,Max=10.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=-10.000000,Max=10.000000))
        UseRotationFrom=PTRS_Actor
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSizeRange=(X=(Min=20.000000,Max=80.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=3000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_Glass_Smoke_Add'
        LifetimeRange=(Min=1.000000,Max=2.000000)
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XGlassParticle_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XGlassParticle_SpriteEmitter2
        Acceleration=(X=0.000000,Y=0.000000,Z=-500.000000)
        DampingFactorRange=(X=(Min=0.300000,Max=0.300000),Y=(Min=0.300000,Max=0.300000),Z=(Min=0.300000,Max=0.300000))
        LightingAttenuationFactor=0.000000
        FadeOut=True
        MaxParticles=70
        ResetAfterChange=True
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-100.000000,Max=100.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-50.000000,Max=50.000000))
        UseRotationFrom=PTRS_Actor
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.200000,Max=0.500000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        DampRotation=True
        RotationDampingFactorRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=-1.000000,Max=1.000000),Z=(Min=-1.000000,Max=1.000000))
        UseRegularSizeScale=False
        StartSizeRange=(X=(Min=8.000000,Max=15.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=3000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Fragment.GFX_Glass_Sprite02_Brighten'
        LifetimeRange=(Min=1.500000,Max=2.500000)
        StartVelocityRange=(X=(Min=-20.000000,Max=20.000000),Y=(Min=-20.000000,Max=20.000000),Z=(Min=50.000000,Max=80.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XGlassParticle_SpriteEmitter2'
}
