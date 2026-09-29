class ComputerObjectControl extends ComputerAccessComponent
	native;

var()	array<EBaseCam> Cameras;
var		int				CameraIdx;

cpptext
{
	virtual UBOOL Access( AEPlayerController *epc );
	virtual UBOOL Exit( AEPlayerController *epc );
	virtual void CheckForErrors( AActor *owner, INT i );
}

defaultproperties
{
    CameraIdx=-1
    CompType="TypeControl"
}