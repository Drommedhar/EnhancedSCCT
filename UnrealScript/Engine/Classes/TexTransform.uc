class TexTransform extends Object
	editinlinenew
	hidecategories(Object)
	abstract
	native;

struct time
{
};

struct native TexFlipParams
{
	var float	FramesU;
	var float	FramesV;
	var float	CurrFrameU;
	var float	CurrFrameV;
	var float	FlipSpeedU;
	var float	FlipSpeedV;
	var float	lastUpdateTime;
	var bool	UseRandomFrame;
	var bool	BlendBetweenFrames;
};

var Matrix24 m_transform;
var float	 m_lastUpdateTime;
