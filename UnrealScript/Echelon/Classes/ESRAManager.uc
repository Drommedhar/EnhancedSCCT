
class ESRAManager extends Object
	native;

var array<ESRA>		    SRAList;

var int					iCurrentSRAIndex;

var	LevelInfo           LevelRef;

cpptext
{
	void	Subscribe(AESRA* poSRA);
	void    Unsubscribe(const AESRA* poSRA);
	void	UpdateVisibility(); 
	AESRA*  GetAvailableSRA(AEAIController* poController) const;
}
