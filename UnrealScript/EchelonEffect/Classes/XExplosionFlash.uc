class XExplosionFlash extends Emitter
    NoUniqueName;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XExplosionFlash_SpriteEmitter0
        ColorScale(0)=(RelativeTime=1.000000,Color=(B=117,G=200,R=255,A=0))
        FadeOut=True
        RespawnDeadParticles=False
        SpinParticles=True
        StartSpinRange=(X=(Min=32768.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=2.000000,RelativeSize=0.000000)
        StartSizeRange=(X=(Min=50.000000,Max=350.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Flare.GFX_Flare_02_Comb'
        LifetimeRange=(Min=0.500000,Max=1.000000)
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XExplosionFlash_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XExplosionFlash_SpriteEmitter1
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-510.000000)
        UseCollision=True
        DampingFactorRange=(X=(Min=0.000000,Max=0.250000),Y=(Min=0.000000,Max=0.250000),Z=(Min=0.000000,Max=0.500000))
        MaxParticles=5
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-50.000000,Max=50.000000),Y=(Min=-50.000000,Max=50.000000),Z=(Min=0.000000,Max=0.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=2.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        StartSizeRange=(X=(Min=1.000000,Max=5.000000),Y=(Min=1.000000,Max=10.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Fragment.GFX_Stone_Grey_Alpha'
        LifetimeRange=(Min=4.000000,Max=2.000000)
        StartVelocityRange=(X=(Min=-200.000000,Max=200.000000),Y=(Min=-200.000000,Max=200.000000),Z=(Min=100.000000,Max=300.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XExplosionFlash_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XExplosionFlash_SpriteEmitter2
        Acceleration=(X=0.000000,Y=0.000000,Z=-200.000000)
        FadeOutStartTime=-10.000000
        FadeOut=True
        MaxParticles=15
        RespawnDeadParticles=False
        StartLocationShape=PTLS_Polar
        StartLocationPolarRange=(X=(Min=-200.000000,Max=200.000000),Y=(Min=100.000000,Max=100.000000),Z=(Min=150.000000,Max=150.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=-0.100000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=1.000000,RelativeSize=50.000000)
        StartSizeRange=(X=(Min=10.000000,Max=10.000000),Y=(Min=10.000000,Max=10.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_DustGray_Add'
        LifetimeRange=(Min=1.000000,Max=2.000000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=175.000000,Max=200.000000))
        StartVelocityRadialRange=(Min=-125.000000,Max=-150.000000)
        VelocityLossRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=4.000000,Max=4.000000))
        GetVelocityDirectionFrom=PTVD_AddRadial
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XExplosionFlash_SpriteEmitter2'
    Begin Object Class=SpriteEmitter Name=XExplosionFlash_SpriteEmitter3
        UseDirectionAs=PTDU_Normal
        FadeOutStartTime=-1.000000
        FadeOut=True
        MaxParticles=1
        RespawnDeadParticles=False
        StartSizeRange=(X=(Min=200.000000,Max=400.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=10000.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Flare.GFX_Flare_01_Comb'
        LifetimeRange=(Min=0.500000,Max=1.000000)
    End Object
    Emitters(3)=SpriteEmitter'EchelonEffect.XExplosionFlash_SpriteEmitter3'
}
