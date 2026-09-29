class EPaperBall extends EGameplayObject obsolete;

defaultproperties
{
    bDamageable=False
    bUsePhysic=True
    Physics=PHYS_Havok
    StaticMesh=None
    Begin Object Class=EHkRigidBody Name=EHkRigidBody3
        hkMass=1.000000
        hkFriction=0.700000
        hkRestitution=0.000000
        hkLinearDamping=0.600000
        hkAngularDamping=1.000000
        hkShapeType=HST_Sphere
        hkShapeSize=(X=7.000000,Y=10.000000,Z=10.000000)
    End Object
    HavokData=EHkRigidBody'EchelonAI.EHkRigidBody3'
}
