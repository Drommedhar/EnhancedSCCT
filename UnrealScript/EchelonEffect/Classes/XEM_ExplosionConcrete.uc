class XEM_ExplosionConcrete extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_ExplosionConcrete_SpriteEmitter0
        FadeOutStartTime=-15.000000
        FadeOut=True
        MaxParticles=8
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-5.000000,Max=5.000000),Y=(Min=-5.000000,Max=5.000000),Z=(Min=-5.000000,Max=5.000000))
        StartLocationShape=PTLS_Polar
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=-0.100000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=1.000000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=20.000000,Max=30.000000),Y=(Min=20.000000,Max=30.000000),Z=(Min=20.000000,Max=30.000000))
        UniformSize=True
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_DustGray_Add'
        LifetimeRange=(Min=1.000000,Max=1.000000)
        StartVelocityRange=(X=(Min=-30.000000,Max=160.000000),Y=(Min=-30.000000,Max=160.000000),Z=(Min=-40.000000,Max=200.000000))
        StartVelocityRadialRange=(Min=-100.000000,Max=-200.000000)
        VelocityLossRange=(X=(Min=6.000000,Max=6.000000),Y=(Min=6.000000,Max=6.000000),Z=(Min=6.000000,Max=6.000000))
        GetVelocityDirectionFrom=PTVD_AddRadial
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_ExplosionConcrete_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XEM_ExplosionConcrete_SpriteEmitter1
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-1500.000000)
        UseCollision=True
        DampingFactorRange=(X=(Min=0.000000,Max=0.250000),Y=(Min=0.000000,Max=0.250000),Z=(Min=0.000000,Max=0.500000))
        UseMaxCollisions=True
        MaxCollisions=(Min=5.000000,Max=10.000000)
        RespawnDeadParticles=False
        StartLocationRange=(X=(Min=-10.000000,Max=10.000000),Y=(Min=-10.000000,Max=10.000000),Z=(Min=-10.000000,Max=10.000000))
        SpinParticles=True
        SpinsPerSecondRange=(X=(Min=0.000000,Max=2.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        StartSizeRange=(X=(Min=1.000000,Max=4.000000),Y=(Min=1.000000,Max=3.000000),Z=(Min=1.000000,Max=2.000000))
        UniformSize=True
        InitialParticlesPerSecond=100000.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Fragment.GFX_Stone_Grey_Alpha'
        LifetimeRange=(Min=4.000000,Max=2.000000)
        StartVelocityRange=(X=(Min=-80.000000,Max=200.000000),Y=(Min=-80.000000,Max=200.000000),Z=(Min=80.000000,Max=600.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XEM_ExplosionConcrete_SpriteEmitter1'
}
