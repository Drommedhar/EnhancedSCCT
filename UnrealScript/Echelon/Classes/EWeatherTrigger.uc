class EWeatherTrigger extends Trigger
	;

var() name              weatherName;
var() bool              bToNextWeather;

//
// Called when something touches the trigger.
//
function Touch( actor Other )
{
	local int i;

	if( IsRelevant( Other ) )
	{
		if ( ReTriggerDelay > 0 )
		{
			if ( Level.TimeSeconds - TriggerTime < ReTriggerDelay )
				return;
			TriggerTime = Level.TimeSeconds;
		}
		
	    // set weather event
	    if ( Level.Weather != None )
	    {
	        if ( bToNextWeather )
                Level.Weather.NextWeather();
            else
	            Level.Weather.SetWeatherFromName(weatherName);
        }

		if( bTriggerOnceOnly )
			// Ignore future touches.
			SetCollision(False);
		else if ( RepeatTriggerTime > 0 )
			SetTimer(RepeatTriggerTime, false);
	}
}

function Trigger( actor Other, pawn EventInstigator,optional Name EventID  )
{
    // set weather event
    if ( Level.Weather != None )
    {
        Level.Weather.SetWeatherFromName(EventID);
    }
}

