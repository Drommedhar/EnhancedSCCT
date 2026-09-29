class XBNK_Book02 extends EGameplayObject;

defaultproperties
{
    bThrowable=True
    bPickable=True
    HitPoints=10
    SpawnableObjects(0)=(SpawnAlwaysOn=False,SpawnClass=Class'EchelonEffect.XEM_Sheets',SpawnOnImpact=False,SpawnOffset=(X=0.000000,Y=0.000000,Z=0.000000),SpawnAtDamagePercent=0.000000,TriggerableActor=None,TriggerableParticleIdx=0)
    StaticMesh=StaticMesh'03_Bank_OBJ.Details.2ndFlrSec_Book02_BNK'
    ColFlagNPCShot=ECF_Block
    HeatOpacity=0.500000
    HeatIntensity=0.100000
    Mass=25.000000
    Begin Object Class=EHkRigidBody Name=EHkRigidBody2
        hkMass=1.000000
        hkFriction=0.700000
        hkRestitution=0.000000
        hkLinearDamping=0.600000
        hkAngularDamping=1.000000
        hkShapeType=HST_Sphere
        hkShapeSize=(X=7.000000,Y=10.000000,Z=10.000000)
    End Object
    HavokData=EHkRigidBody'EchelonGameObject.EHkRigidBody2'
}
