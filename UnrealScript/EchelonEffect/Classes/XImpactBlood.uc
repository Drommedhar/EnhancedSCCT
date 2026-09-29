class XImpactBlood extends Emitter
	 NoUniqueName;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XImpactBlood_SpriteEmitter0
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-1000.000000)
        UseColorScale=True
        ColorMultiplierRange=(X=(Min=0.800000,Max=0.800000),Y=(Min=0.800000,Max=0.800000),Z=(Min=0.800000,Max=0.800000))
        FadeOutStartTime=0.500000
        MaxParticles=3
        RespawnDeadParticles=False
        UseRotationFrom=PTRS_Actor
        UseSizeScale=True
        UseRegularSizeScale=False
        StartSizeRange=(X=(Min=0.500000,Max=0.500000),Y=(Min=2.000000,Max=4.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=40.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.blood.GFX_Blood_Alpha'
        LifetimeRange=(Min=1.000000,Max=3.000000)
        StartVelocityRange=(X=(Min=100.000000,Max=120.000000),Y=(Min=-100.000000,Max=100.000000),Z=(Min=150.000000,Max=100.000000))
        VelocityLossRange=(X=(Min=0.000000,Max=2.000000),Y=(Min=0.000000,Max=2.000000),Z=(Min=0.000000,Max=2.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XImpactBlood_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XImpactBlood_SpriteEmitter1
        UseColorScale=True
        ColorMultiplierRange=(X=(Min=0.800000,Max=0.800000),Y=(Min=0.800000,Max=0.800000),Z=(Min=0.800000,Max=0.800000))
        FadeOutStartTime=0.100000
        FadeOut=True
        MaxParticles=1
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=8.000000,Max=8.000000),Y=(Min=1.000000,Max=0.100000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=20000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.blood.GFX_Blood_Alpha'
        LifetimeRange=(Min=0.200000,Max=0.200000)
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XImpactBlood_SpriteEmitter1'
}
