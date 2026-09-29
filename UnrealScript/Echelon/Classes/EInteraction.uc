class EInteraction extends Interaction;

var EPlayerController EPC;

function Setup( EPlayerController PlayerController )
{
	EPC = PlayerController;

	if( EPC == None )
		Log(self$" ERROR: got an invalid PlayerController");
}

