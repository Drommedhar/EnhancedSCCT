class ComputerUpload extends ComputerAccessComponent
	native;
enum ECompUploadType
{
	ULTYPE_Email,
	ULTYPE_Virus,
};

var() ECompUploadType	Type;


cpptext
{
	virtual UBOOL Access( AEPlayerController *epc );
}

defaultproperties
{
    eObjective=eCMPOBJ_OtherObj
    CompType="TypeObjective"
}
