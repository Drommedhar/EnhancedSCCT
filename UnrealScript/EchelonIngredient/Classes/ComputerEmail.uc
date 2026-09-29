class ComputerEmail extends ComputerAccessComponent
	native;

var() String EmailFrom;
var() String EmailTo;
var() String EmailDate;
var() String EmailSubject;
var() String EmailBody;



var bool bLocalized;

cpptext
{
	virtual void SetLocalization();
	virtual UBOOL Access( AEPlayerController *epc );
}

defaultproperties
{
    CompType="TypeEmail"
}