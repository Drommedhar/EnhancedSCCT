class ComputerImage extends ComputerAccessComponent
	native;

var()	array<Material> Images;
var		int				ImageIdx;

cpptext
{
	virtual UBOOL Access( AEPlayerController *epc );
}

defaultproperties
{
    ImageIdx=-1
    CompType="TypeImage"
}