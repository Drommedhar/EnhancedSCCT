class EChair extends EFurniture
	native;

var(Chair)	bool	bDeskChair;

cpptext
{
	virtual eFurnitureKind GetFurnitureKind(){return FK_Chair;};
	virtual UBOOL IsDeskChair(){return bDeskChair;};
}
