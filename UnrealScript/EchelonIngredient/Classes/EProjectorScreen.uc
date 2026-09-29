class EProjectorScreen extends EGameplayObject
    native;

var() array<Material>	Screens;
var() int				SkinIdx;
var   int				ScreenIdx;

function Trigger( actor other, Pawn eventInstigator, optional name eventID )
{
	Super.Trigger(Other, EventInstigator, EventID);
	switch( EventID )
	{
	case 'Toggle':
		NextSlide();
		break;
	case 'Deactivate':
		StopSlide();
		break;
	}
}

function NextSlide()
{
	ScreenIdx++;
	if( ScreenIdx >= Screens.Length )
		ScreenIdx = 0;
	Skins[SkinIdx] = Screens[ScreenIdx];
}

function StopSlide()
{
	ScreenIdx = -1;
	Skins.Remove(0, Skins.Length);
}

cpptext
{
    virtual UBOOL CollectTextures(TArray<UTexture*> &tex, const FZoneBits *_zonebits);
}

defaultproperties
{
    ScreenIdx=-1
    bDynSkinOverwrite=true
}