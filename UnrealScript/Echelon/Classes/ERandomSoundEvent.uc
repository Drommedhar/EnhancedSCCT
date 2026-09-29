class ERandomSoundEvent extends Object
	hideCategories(Object)
	editInLineNew
	native;


var() array<Sound> Sounds;
var() bool		   DontAllowConsecutivePlay;
var() bool		   RandomBingo;

var bool bInit;
var int LastPlayed;
var int Played;

native(1666) final function int GetRandom();

event int PlayRandom( Actor Owner, float Delay )
{
	return Play( Owner, Delay );
}

function int Play( Actor Owner, float Delay )
{
	local int iChosen;

	if ( bInit == false )
	{
		LastPlayed = -1;
		Played = 0;
		bInit = true;
	}

	iChosen = GetRandom();

	if ( Delay != 0.0f )
		Owner.AddSoundRequest( Sounds[iChosen], SLOT_SFX, Delay );
	else
		Owner.PlaySound( Sounds[iChosen], SLOT_SFX );

	return iChosen;
}

defaultproperties
{
    RandomBingo=true
}