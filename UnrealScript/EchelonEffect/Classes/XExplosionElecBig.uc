class XExplosionElecBig extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XExplosionElecBig_SpriteEmitter0
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=255,G=0,R=0,A=0))
        ColorScale(1)=(RelativeTime=0.500000,Color=(B=255,G=0,R=0,A=0))
        ColorScale(2)=(RelativeTime=0.501000,Color=(B=0,G=0,R=0,A=0))
        ColorScale(3)=(RelativeTime=1.000000,Color=(B=0,G=0,R=0,A=0))
        ColorScaleRepeats=5.000000
        FadeOutStartTime=0.100000
        FadeOut=True
        FadeInEndTime=0.100000
        MaxParticles=2
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=25.000000,Max=50.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=400.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Explosion.explosion_Add_Comb'
        LifetimeRange=(Min=0.500000,Max=0.750000)
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XExplosionElecBig_SpriteEmitter0'
    Begin Object Class=SpriteEmitter Name=XExplosionElecBig_SpriteEmitter1
        UseDirectionAs=PTDU_Up
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=255,G=0,R=0,A=0))
        ColorScale(1)=(RelativeTime=0.500000,Color=(B=255,G=0,R=0,A=0))
        ColorScale(2)=(RelativeTime=0.501000,Color=(B=0,G=0,R=0,A=0))
        ColorScale(3)=(RelativeTime=1.000000,Color=(B=0,G=0,R=0,A=0))
        ColorScaleRepeats=5.000000
        FadeOut=True
        MaxParticles=5
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=50.000000,Max=75.000000),Y=(Min=30.000000,Max=30.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=400.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Lightning.GFX_Lightning_Add'
        LifetimeRange=(Min=0.200000,Max=0.250000)
        StartVelocityRange=(X=(Min=-1.000000,Max=1.000000),Y=(Min=-1.000000,Max=1.000000),Z=(Min=-1.000000,Max=1.000000))
    End Object
    Emitters(1)=SpriteEmitter'EchelonEffect.XExplosionElecBig_SpriteEmitter1'
    Begin Object Class=SpriteEmitter Name=XExplosionElecBig_SpriteEmitter2
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=0,G=0,R=0,A=0))
        ColorScale(1)=(RelativeTime=0.500000,Color=(B=0,G=0,R=0,A=0))
        ColorScale(2)=(RelativeTime=0.501000,Color=(B=255,G=255,R=255,A=0))
        ColorScale(3)=(RelativeTime=1.000000,Color=(B=255,G=255,R=255,A=0))
        ColorScaleRepeats=5.000000
        FadeOut=True
        MaxParticles=2
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=75.000000,Max=100.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Explosion.explosion_Add_Comb'
        LifetimeRange=(Min=0.250000,Max=0.500000)
    End Object
    Emitters(2)=SpriteEmitter'EchelonEffect.XExplosionElecBig_SpriteEmitter2'
    Begin Object Class=SpriteEmitter Name=XExplosionElecBig_SpriteEmitter3
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=255,G=255,R=255,A=0))
        ColorScale(1)=(RelativeTime=0.500000,Color=(B=255,G=255,R=255,A=0))
        ColorScale(2)=(RelativeTime=0.501000,Color=(B=0,G=0,R=0,A=0))
        ColorScale(3)=(RelativeTime=1.000000,Color=(B=0,G=0,R=0,A=0))
        ColorScaleRepeats=3.000000
        FadeOut=True
        MaxParticles=1
        RespawnDeadParticles=False
        SpinParticles=True
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=50.000000,Max=75.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Explosion.GFX_explosion_02_Comb'
        LifetimeRange=(Min=0.100000,Max=0.500000)
    End Object
    Emitters(3)=SpriteEmitter'EchelonEffect.XExplosionElecBig_SpriteEmitter3'
    Begin Object Class=SpriteEmitter Name=XExplosionElecBig_SpriteEmitter4
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=255,G=255,R=255,A=0))
        ColorScale(1)=(RelativeTime=0.500000,Color=(B=255,G=255,R=255,A=0))
        ColorScale(2)=(RelativeTime=0.501000,Color=(B=0,G=0,R=0,A=0))
        ColorScale(3)=(RelativeTime=1.000000,Color=(B=0,G=0,R=0,A=0))
        ColorScaleRepeats=5.000000
        FadeOut=True
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.500000)
        SizeScale(1)=(RelativeTime=0.400000,RelativeSize=0.500000)
        SizeScale(2)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=50.000000,Max=50.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=20.000000
        AutomaticInitialSpawning=False
        Material=SCX_combine_material'SFX_Tex.Fire.GFX_Fire_A_Comb'
        LifetimeRange=(Min=0.500000,Max=0.500000)
        StartVelocityRange=(X=(Min=0.000000,Max=0.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=50.000000))
    End Object
    Emitters(4)=SpriteEmitter'EchelonEffect.XExplosionElecBig_SpriteEmitter4'
    Begin Object Class=SpriteEmitter Name=XExplosionElecBig_SpriteEmitter5
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=255,G=255,R=255,A=0))
        ColorScale(1)=(RelativeTime=0.500000,Color=(B=255,G=255,R=255,A=0))
        ColorScale(2)=(RelativeTime=0.501000,Color=(B=0,G=0,R=0,A=0))
        ColorScale(3)=(RelativeTime=1.000000,Color=(B=0,G=0,R=0,A=0))
        ColorScaleRepeats=5.000000
        FadeOut=True
        RespawnDeadParticles=False
        SpinParticles=True
        SpinCCWorCW=(X=0.000000,Y=0.000000,Z=0.000000)
        SpinsPerSecondRange=(X=(Min=0.050000,Max=0.100000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=1.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=35.000000,Max=45.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=140.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_SmokeBain_HOK_Brighten'
        StartVelocityRange=(X=(Min=-100.000000,Max=100.000000),Y=(Min=-100.000000,Max=100.000000),Z=(Min=-20.000000,Max=700.000000))
        VelocityLossRange=(X=(Min=10.000000,Max=10.000000),Y=(Min=2.000000,Max=2.000000),Z=(Min=4.000000,Max=4.000000))
    End Object
    Emitters(5)=SpriteEmitter'EchelonEffect.XExplosionElecBig_SpriteEmitter5'
    Begin Object Class=SpriteEmitter Name=XExplosionElecBig_SpriteEmitter6
        FadeOut=True
        FadeInEndTime=0.500000
        MaxParticles=8
        RespawnDeadParticles=False
        SpinParticles=True
        SpinCCWorCW=(X=0.000000,Y=0.000000,Z=0.000000)
        SpinsPerSecondRange=(X=(Min=0.025000,Max=0.050000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=1.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=35.000000,Max=45.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=140.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.smoke.GFX_SmokeBain_HOK_Brighten'
        StartVelocityRange=(X=(Min=-100.000000,Max=100.000000),Y=(Min=-100.000000,Max=100.000000),Z=(Min=-20.000000,Max=700.000000))
        VelocityLossRange=(X=(Min=10.000000,Max=10.000000),Y=(Min=2.000000,Max=2.000000),Z=(Min=4.000000,Max=4.000000))
    End Object
    Emitters(6)=SpriteEmitter'EchelonEffect.XExplosionElecBig_SpriteEmitter6'
    Begin Object Class=SpriteEmitter Name=XExplosionElecBig_SpriteEmitter7
        FadeOut=True
        MaxParticles=2
        RespawnDeadParticles=False
        SpinParticles=True
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=50.000000,Max=50.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Lightning.GFX_Lightning_Add'
        LifetimeRange=(Min=0.200000,Max=0.300000)
    End Object
    Emitters(7)=SpriteEmitter'EchelonEffect.XExplosionElecBig_SpriteEmitter7'
    Begin Object Class=SpriteEmitter Name=XExplosionElecBig_SpriteEmitter8
        UseColorScale=True
        ColorScale(0)=(RelativeTime=0.000000,Color=(B=0,G=0,R=0,A=0))
        ColorScale(1)=(RelativeTime=0.500000,Color=(B=0,G=0,R=0,A=0))
        ColorScale(2)=(RelativeTime=0.501000,Color=(B=255,G=79,R=79,A=0))
        ColorScale(3)=(RelativeTime=1.000000,Color=(B=255,G=79,R=79,A=0))
        ColorScaleRepeats=5.000000
        MaxParticles=4
        RespawnDeadParticles=False
        SpinParticles=True
        StartSpinRange=(X=(Min=0.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=0.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=1.000000)
        StartSizeRange=(X=(Min=10.000000,Max=30.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=1.000000))
        UniformSize=True
        InitialParticlesPerSecond=400.000000
        AutomaticInitialSpawning=False
        Material=SCX_particle_material'SFX_Tex.Lightning.Electricity'
        LifetimeRange=(Min=0.500000,Max=0.500000)
    End Object
    Emitters(8)=SpriteEmitter'EchelonEffect.XExplosionElecBig_SpriteEmitter8'
    Begin Object Class=SpriteEmitter Name=XExplosionElecBig_SpriteEmitter9
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-980.000000)
        MaxParticles=20
        RespawnDeadParticles=False
        StartSizeRange=(X=(Min=0.050000,Max=0.150000),Y=(Min=0.500000,Max=3.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=100.000000
        AutomaticInitialSpawning=False
        Material=SCX_glow_material'SFX_Tex.Fire.GFX_Spark_02_Glow'
        StartVelocityRange=(X=(Min=-100.000000,Max=100.000000),Y=(Min=-100.000000,Max=100.000000),Z=(Min=0.000000,Max=500.000000))
    End Object
    Emitters(9)=SpriteEmitter'EchelonEffect.XExplosionElecBig_SpriteEmitter9'
    Begin Object Class=SpriteEmitter Name=XExplosionElecBig_SpriteEmitter10
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-500.000000)
        MaxParticles=50
        RespawnDeadParticles=False
        UseSizeScale=True
        UseRegularSizeScale=False
        StartSizeRange=(X=(Min=0.050000,Max=0.150000),Y=(Min=0.500000,Max=3.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=400.000000
        AutomaticInitialSpawning=False
        Material=SCX_glow_material'SFX_Tex.Fire.GFX_Spark_02_Glow'
        StartVelocityRange=(X=(Min=450.000000,Max=750.000000),Y=(Min=-350.000000,Max=350.000000),Z=(Min=-250.000000,Max=250.000000))
        VelocityLossRange=(X=(Min=4.000000,Max=4.000000),Y=(Min=5.000000,Max=5.000000),Z=(Min=2.000000,Max=2.000000))
    End Object
    Emitters(10)=SpriteEmitter'EchelonEffect.XExplosionElecBig_SpriteEmitter10'
    Begin Object Class=SpriteEmitter Name=XExplosionElecBig_SpriteEmitter11
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-500.000000)
        ColorScaleRepeats=5.000000
        FadeOut=True
        RespawnDeadParticles=False
        StartSizeRange=(X=(Min=0.050000,Max=0.150000),Y=(Min=0.500000,Max=3.000000),Z=(Min=1.000000,Max=1.000000))
        InitialParticlesPerSecond=500.000000
        AutomaticInitialSpawning=False
        Material=SCX_glow_material'SFX_Tex.Fire.GFX_Spark_02_Glow'
        StartVelocityRange=(X=(Min=0.000000,Max=-500.000000),Y=(Min=-350.000000,Max=350.000000),Z=(Min=-100.000000,Max=100.000000))
        VelocityLossRange=(X=(Min=5.000000,Max=5.000000),Y=(Min=5.000000,Max=5.000000),Z=(Min=2.000000,Max=2.000000))
    End Object
    Emitters(11)=SpriteEmitter'EchelonEffect.XExplosionElecBig_SpriteEmitter11'
}
