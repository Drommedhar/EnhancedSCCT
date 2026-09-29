class XGunMuzzleLauncherReload extends Emitter
	NoUniqueName;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XGunMuzzleLauncherReload_SpriteEmitter0
        Acceleration=(X=0.000000,Y=0.000000,Z=20.000000)
        FadeOutStartTime=-5.000000
        FadeOut=True
        MaxParticles=3
        RespawnDeadParticles=False
        UseRotationFrom=PTRS_Actor
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=-0.020000,Max=0.021000),Y=(Min=-0.020000,Max=0.020000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=1.000000,RelativeSize=5.000000)
        StartSizeRange=(X=(Min=2.000000,Max=3.000000),Y=(Min=2.000000,Max=3.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=1000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_Black_Smoke_2_Brighten'
        LifetimeRange=(Min=1.000000,Max=1.500000)
        StartVelocityRange=(X=(Min=5.000000,Max=10.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        VelocityLossRange=(X=(Min=2.000000,Max=3.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XGunMuzzleLauncherReload_SpriteEmitter0'
    Begin Object Class=MeshEmitter Name=XGunMuzzleLauncherReload_MeshEmitter0
        StaticMesh=StaticMesh'Ingredients_obj.Equipment_SAM.20mmCS_SAM'
        Acceleration=(X=0.000000,Y=0.000000,Z=-300.000000)
        UseCollision=True
        DampingFactorRange=(X=(Min=0.000000,Max=0.500000),Y=(Min=0.000000,Max=0.500000),Z=(Min=0.000000,Max=0.500000))
        UseCollisionPlanes=True
        MaxCollisions=(Min=1.000000,Max=1.000000)
        MaxParticles=1
        RespawnDeadParticles=False
        UseRotationFrom=PTRS_Actor
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.500000,Max=1.000000),Z=(Min=0.000000,Max=0.000000))
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        LifetimeRange=(Min=1.500000,Max=2.000000)
        StartVelocityRange=(X=(Min=20.000000,Max=50.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=-50.000000,Max=-100.000000))
    End Object
    Emitters(1)=MeshEmitter'EchelonEffect.XGunMuzzleLauncherReload_MeshEmitter0'
}
