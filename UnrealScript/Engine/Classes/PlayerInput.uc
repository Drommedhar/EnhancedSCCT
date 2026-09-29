// ***********************************************************************************************
// * BEGIN UBI MODIF 
// * dchabot (13 nov. 2001)
// ***********************************************************************************************

class PlayerInput extends Object within PlayerController
	config(User)
	native
	transient;

var globalconfig	bool	bInvertMouseUp;
var globalconfig	bool	bInvertMouseSide;
var globalconfig	float	MouseSensitivity;

//=============================================================================
// Input related functions.

// Postprocess the player's input.
event PlayerInput( float DeltaTime )
{
	// Add mouse
	//log("[PlayerInput update] "$Name$" | aTurn "$aTurn$" | aLookUp "$aLookUp$" | aMouseX "$aMouseX$" | aMouseY "$aMouseY);
	aTurn += aMouseX / DeltaTime;
	aLookUp += aMouseY / DeltaTime;

	if(bInvertMouseUp)
		aLookUp = -aLookUp;
	if(bInvertMouseSide)
		aTurn = -aTurn;

	if( bStopInput )
	{
		aBakStrafe = aStrafe;
		aBakForward = aForward;
		aStrafe = 0;
		aForward = 0;

		if (!bOverrideStopInput)
		{
			aTurn = 0;
			aLookUp = 0;
			aMouseX = 0;
			aMouseY = 0;
		}

		bFire = 0;
		bAltFire = 0;
	}

	// Handle walking.
	//HandleWalking();
}


// ***********************************************************************************************
// * END UBI MODIF 
// * dchabot (13 nov. 2001)
// ***********************************************************************************************

defaultproperties
{
    MouseSensitivity=100.0000000
}