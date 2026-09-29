class XLiquidSpill extends Emitter;

function PostBeginPlay()
{
	Super.PostBeginPlay();
	SetBase(Owner);
}

function Timer()
{
	GotoState('s_DyingSpill');
}

state s_DyingSpill
{
	function Tick( float deltaTime )
	{
		Emitters[0].MaxAbsVelocity.X -= DeltaTime * 100;

		//Log(Emitters[0].MaxAbsVelocity.X);

		if( Emitters[0].MaxAbsVelocity.X <= 0 )
		{
			Kill();
		}
	}
}

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XLiquidSpill_SpriteEmitter0
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-980.000000)
        DampingFactorRange=(X=(Min=0.500000,Max=0.500000),Y=(Min=0.500000,Max=0.500000),Z=(Min=0.200000,Max=0.200000))
        CoordinateSystem=PTCS_Relative
        MaxParticles=40
        StartSpinRange=(X=(Min=32768.000000,Max=32768.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        UseSizeScale=True
        UseRegularSizeScale=False
        SizeScale(0)=(RelativeTime=0.000000,RelativeSize=1.000000)
        SizeScale(1)=(RelativeTime=1.000000,RelativeSize=2.000000)
        StartSizeRange=(X=(Min=1.000000,Max=1.000000),Y=(Min=6.000000,Max=6.000000),Z=(Min=1.000000,Max=1.000000))
        Material=SCX_particle_material'SFX_Tex.water.GFX_Water_Splash_Bullet_Add'
        LifetimeRange=(Min=1.000000,Max=1.000000)
        StartVelocityRange=(X=(Min=100.000000,Max=100.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        MaxAbsVelocity=(X=300.000000,Y=0.000000,Z=0.000000)
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XLiquidSpill_SpriteEmitter0'
}
