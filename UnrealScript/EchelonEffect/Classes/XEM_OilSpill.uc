class XEM_OilSpill extends Emitter;

defaultproperties
{
    Begin Object Class=SpriteEmitter Name=XEM_OilSpill_SpriteEmitter0
        UseDirectionAs=PTDU_Up
        Acceleration=(X=0.000000,Y=0.000000,Z=-1900.000000)
        UseCollision=True
        DampingFactorRange=(X=(Min=0.200000,Max=0.200000),Y=(Min=0.200000,Max=0.200000),Z=(Min=0.200000,Max=0.200000))
        CoordinateSystem=PTCS_Relative
        MaxParticles=40
        UseSizeScale=True
        StartSizeRange=(X=(Min=1.000000,Max=1.000000),Y=(Min=6.000000,Max=6.000000),Z=(Min=1.000000,Max=1.000000))
        Material=SCX_particle_material'SFX_Tex.Oil.GFX_Oil_Spill'
        LifetimeRange=(Min=0.470000,Max=0.470000)
        StartVelocityRange=(X=(Min=200.000000,Max=200.000000),Y=(Min=0.000000,Max=0.000000),Z=(Min=0.000000,Max=0.000000))
        MaxAbsVelocity=(X=300.000000,Y=0.000000,Z=0.000000)
    End Object
    Emitters(0)=SpriteEmitter'EchelonEffect.XEM_OilSpill_SpriteEmitter0'
}
