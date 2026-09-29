class ComputerMusic extends ComputerAccessComponent
	native;

var()	array<Sound>	Musics;
var		int				MusicIdx;

cpptext
{
	virtual UBOOL Access( AEPlayerController *epc );
}

defaultproperties
{
    MusicIdx=-1
    CompType="TypeMusic"
}