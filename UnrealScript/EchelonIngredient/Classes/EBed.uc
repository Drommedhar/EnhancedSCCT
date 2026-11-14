class EBed extends EFurniture
	native;

var(Bed)	bool	bEnterRight;
var(Bed)	bool	bEnterLeft;

cpptext
{
	virtual eFurnitureKind GetFurnitureKind(){return FK_Bed;};
	virtual void GetEnterSides(UBOOL &_bEnterRight, UBOOL &_bEnterLeft){_bEnterRight=bEnterRight;_bEnterLeft=bEnterLeft;};
}

defaultproperties
{
    bEnterRight=True
    bEnterLeft=True
}