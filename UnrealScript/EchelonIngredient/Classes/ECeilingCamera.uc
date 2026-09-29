class ECeilingCamera extends EBaseCam
	native;

event SetDefaults()
{
	Super.SetDefaults();
	if(Mesh == None)
		SetMesh(SkeletalMesh(DynamicLoadObject("Ingredients_Skel.SCX_Ceiling_Camera", class'SkeletalMesh')));
	if(SensorBaseMesh == None)
        SensorBaseMesh = StaticMesh(DynamicLoadObject("Ingredients_obj.Ceiling_Camera.SCX_Ceiling_Camera_Dock", class'StaticMesh'));
}

cpptext
{
	// ESensor
	virtual void SetSensorRotation( const FRotator &NewRotation );
}

defaultproperties
{
    PatrolAngle=360
    VisionOffset=(X=14.0000000,Y=0.0000000,Z=0.0000000)
    ArmBone="arm"
    CollisionRadius=20.0000000
    CollisionHeight=25.0000000
}