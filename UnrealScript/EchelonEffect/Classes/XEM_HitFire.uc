class XEM_HitFire extends Emitter;

function PostBeginPlay()
{
    super.PostBeginPlay();
	spawn(class'XEM_HitFire_A', self);
}

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_HitFire_SpriteEmitter0
        MaxParticles=1
        SpinParticles=True
        StartSpinRange=(X=(Min=32768.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        StartSizeRange=(X=(Min=80.000000,Max=120.000000),Y=(Min=1.000000,Max=1.000000),Z=(Min=1.000000,Max=50.000000))
        UniformSize=True
        Material=SCX_combine_material'SFX_Tex.Fire.Fire_petit_Comb'
        LifetimeRange=(Min=9.000000,Max=9.000000)
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_HitFire_SpriteEmitter0'
    bSideFadeEffect=True
    DrawScale=0.500000
    HeatOpacity=0.500000
    HeatIntensity=4.000000
}
