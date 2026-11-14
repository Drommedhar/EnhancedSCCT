// UWindowEditBox - simple edit box, for use in other controls such as
// UWindowComboxBoxControl, UWindowEditBoxControl etc.

class UWindowEditBox extends UWindowDialogControl;

var string		Value;
var string		Value2;
var int			CaretOffset;
var int			MaxLength;
var float		LastDrawTime;
var bool		bShowCaret;
var float		Offset;
var UWindowDialogControl	NotifyOwner;
var bool		bNumericOnly;
var bool		bNumericFloat;
var bool		bCanEdit;
var bool		bAllSelected;
var bool		bSelectOnFocus;
var bool		bDelayedNotify;
var bool		bChangePending;
var bool		bControlDown;
var bool		bShiftDown;
var bool		bHistory;
var bool		bKeyDown;
var UWindowEditBoxHistory	HistoryList;
var UWindowEditBoxHistory	CurrentHistory;

function Created()
{
	Super.Created();
	bCanEdit = true;
	bControlDown = false;
	bShiftDown = false;

	MaxLength = 255;
	CaretOffset = 0;
	Offset = 0;
	LastDrawTime = 0.0;
}

function SetHistory(bool bInHistory)
{
	bHistory = bInHistory;

	if (bHistory && HistoryList == None)
	{
		HistoryList = new(None) class'UWindowEditBoxHistory';
		HistoryList.SetupSentinel();
		CurrentHistory = None;
	}
	else
	if (!bHistory && HistoryList != None)
	{
		HistoryList = None;
		CurrentHistory = None;
	}
}

function SetEditable(bool bEditable)
{
	bCanEdit = bEditable;
}

function SetValue(string NewValue, optional string NewValue2)
{
	Value = NewValue;
	Value2 = NewValue2;

	if (CaretOffset > Len(Value))
		CaretOffset = Len(Value);
	Notify(DE_Change);
}

function Clear()
{
	CaretOffset = 0;
	Value = "";
	Value2 = "";
	bAllSelected = false;
	if (bDelayedNotify)
		bChangePending = true;
	else
		Notify(DE_Change);
}

function SelectAll()
{
	if (bCanEdit && Value != "")
	{
		CaretOffset = Len(Value);
		bAllSelected = true;
	}
}

function string GetValue()
{
	return Value;
}

function string GetValue2()
{
	return Value2;
}

function Notify(byte E)
{
	if (NotifyOwner != None)
	{
		NotifyOwner.Notify(E);
	}
	else
	{
		Super.Notify(E);
	}
}

function InsertText(string Text)
{
	local int i;

	for (i = 0; i < Len(Text); i++)
		Insert(Asc(Mid(Text, i, 1)));
}

// Inserts a character at the current caret position
function bool Insert(byte C)
{
	local string	NewValue;

	NewValue = Left(Value, CaretOffset) $ Chr(C) $ Mid(Value, CaretOffset);

	if (Len(NewValue) > MaxLength)
		return false;

	CaretOffset++;

	Value = NewValue;
	if (bDelayedNotify)
		bChangePending = true;
	else
		Notify(DE_Change);
	return true;
}

function bool Backspace()
{
	local string	NewValue;

	if (CaretOffset == 0) return false;

	NewValue = Left(Value, CaretOffset - 1) $ Mid(Value, CaretOffset);
	CaretOffset--;

	Value = NewValue;
	if (bDelayedNotify)
		bChangePending = true;
	else
		Notify(DE_Change);
	return true;
}

function bool Delete()
{
	local string	NewValue;

	if (CaretOffset == Len(Value)) return false;

	NewValue = Left(Value, CaretOffset) $ Mid(Value, CaretOffset + 1);

	Value = NewValue;
	Notify(DE_Change);
	return true;
}

function bool WordLeft()
{
	while (CaretOffset > 0 && Mid(Value, CaretOffset - 1, 1) == " ")
		CaretOffset--;
	while (CaretOffset > 0 && Mid(Value, CaretOffset - 1, 1) != " ")
		CaretOffset--;

	LastDrawTime = GetLevel().TimeSeconds;
	bShowCaret = true;

	return true;
}

function bool MoveLeft()
{
	if (CaretOffset == 0) return false;
	CaretOffset--;

	LastDrawTime = GetLevel().TimeSeconds;
	bShowCaret = true;

	return true;
}

function bool MoveRight()
{
	if (CaretOffset == Len(Value)) return false;
	CaretOffset++;

	LastDrawTime = GetLevel().TimeSeconds;
	bShowCaret = true;

	return true;
}

function bool WordRight()
{
	while (CaretOffset < Len(Value) && Mid(Value, CaretOffset, 1) != " ")
		CaretOffset++;
	while (CaretOffset < Len(Value) && Mid(Value, CaretOffset, 1) == " ")
		CaretOffset++;

	LastDrawTime = GetLevel().TimeSeconds;
	bShowCaret = true;

	return true;
}

function bool MoveHome()
{
	CaretOffset = 0;

	LastDrawTime = GetLevel().TimeSeconds;
	bShowCaret = true;

	return true;
}

function bool MoveEnd()
{
	CaretOffset = Len(Value);

	LastDrawTime = GetLevel().TimeSeconds;
	bShowCaret = true;

	return true;
}

function EditCopy()
{
	if (bAllSelected || !bCanEdit)
		GetPlayerOwner().CopyToClipboard(Value);
}

function EditPaste()
{
	if (bCanEdit)
	{
		if (bAllSelected)
			Clear();
		InsertText(GetPlayerOwner().PasteFromClipboard());
	}
}

function EditCut()
{
	if (bCanEdit)
	{
		if (bAllSelected)
		{
			GetPlayerOwner().CopyToClipboard(Value);
			bAllSelected = false;
			Clear();
		}
	}
	else
		EditCopy();
}

function KeyPressed(int Key, float MouseX, float MouseY)
{
	if (bCanEdit && bKeyDown)
	{
		if (!bControlDown)
		{
			if (bAllSelected)
				Clear();

			bAllSelected = false;

			if (bNumericOnly)
			{
				if (Key >= 0x30 && Key <= 0x39)
				{
					Insert(Key);
				}
			}
			else
			{
				if (Key >= 0x20 && Key < 0x80)
				{
					Insert(Key);
				}
			}
		}
	}
}

function KeyUp(int Key, float X, float Y)
{
	local PlayerController P;
	bKeyDown = false;
	P = GetPlayerOwner();
	switch (Key)
	{
		case P.Player.Console.EInputKey.IK_Ctrl:
			bControlDown = false;
			break;
		case P.Player.Console.EInputKey.IK_Shift:
			bShiftDown = false;
			break;
	}
}

function KeyDown(int Key, float X, float Y)
{
	local EInputKey K;

	bKeyDown = true;

	switch (Key)
	{
		case 0x11:
			bControlDown = true;
			break;
		case 0x10:
			bShiftDown = true;
			break;
		case 0x1B:
			break;
		case 0x0D:
			if (bCanEdit)
			{
				if (bHistory)
				{
					if (Value != "")
					{
						CurrentHistory = UWindowEditBoxHistory(HistoryList.Insert(class'UWindowEditBoxHistory'));
						CurrentHistory.HistoryText = Value;
					}
					CurrentHistory = HistoryList;
				}
				Notify(DE_EnterPressed);
			}
			break;
		case 0xEC:
			if (bCanEdit)
				Notify(DE_WheelUpPressed);
			break;
		case 0xED:
			if (bCanEdit)
				Notify(DE_WheelDownPressed);
			break;

		case 0x27:
			if (bCanEdit)
			{
				if (bControlDown)
					WordRight();
				else
					MoveRight();
			}
			bAllSelected = false;
			break;
		case 0x25:
			if (bCanEdit)
			{
				if (bControlDown)
					WordLeft();
				else
					MoveLeft();
			}
			bAllSelected = false;
			break;
		case 0x26:
			if (bCanEdit && bHistory)
			{
				bAllSelected = false;
				if (CurrentHistory != None && CurrentHistory.Next != None)
				{
					CurrentHistory = UWindowEditBoxHistory(CurrentHistory.Next);
					SetValue(CurrentHistory.HistoryText);
					MoveEnd();
				}
			}
			break;
		case 0x28:
			if (bCanEdit && bHistory)
			{
				bAllSelected = false;
				if (CurrentHistory != None && CurrentHistory.Prev != None)
				{
					CurrentHistory = UWindowEditBoxHistory(CurrentHistory.Prev);
					SetValue(CurrentHistory.HistoryText);
					MoveEnd();
				}
			}
			break;
		case 0x24:
			if (bCanEdit)
				MoveHome();
			bAllSelected = false;
			break;
		case 0x23:
			if (bCanEdit)
				MoveEnd();
			bAllSelected = false;
			break;
		case 0x08:
			if (bCanEdit)
			{
				if (bAllSelected)
					Clear();
				else
					Backspace();
			}
			bAllSelected = false;
			break;
		case 0x2E:
			if (bCanEdit)
			{
				if (bAllSelected)
					Clear();
				else
					Delete();
			}
			bAllSelected = false;
			break;
		case 0xBE:
		case 0x6E:
			if (bNumericFloat)
				Insert(Asc("."));
			break;
		default:
			if (bControlDown)
			{
				if (Key == Asc("c") || Key == Asc("C"))
					EditCopy();

				if (Key == Asc("v") || Key == Asc("V"))
					EditPaste();

				if (Key == Asc("x") || Key == Asc("X"))
					EditCut();
			}
			else
			{
				if (NotifyOwner != None)
					NotifyOwner.KeyDown(Key, X, Y);
				else
					Super.KeyDown(Key, X, Y);
			}

			break;
	}
}

function Click(float X, float Y)
{
	Notify(DE_Click);
}

function LMouseDown(float X, float Y)
{
	Super.LMouseDown(X, Y);
	Notify(DE_LMouseDown);
}

function Paint(Canvas C, float X, float Y)
{
	local float W, H;
	local float TextY;

	C.Font = Root.Fonts[Font];

	TextSize(C, "A", W, H);
	TextY = (WinHeight - H) / 2;

	TextSize(C, Left(Value, CaretOffset), W, H);

	C.SetDrawColor(255, 255, 255);

	if (W + Offset < 0)
		Offset = -W;

	if (W + Offset > (WinWidth - 2))
	{
		Offset = (WinWidth - 2) - W;
		if (Offset > 0) Offset = 0;
	}

	C.DrawColor = TextColor;

	if (bAllSelected)
	{
		DrawStretchedTexture(C, Offset + 1, TextY, W, H, Texture'UWindow.WhiteTexture');

		// Invert Colors
		C.SetDrawColor(255 ^ C.DrawColor.R, 255 ^ C.DrawColor.G, 255 ^ C.DrawColor.B);
	}

	ClipText(C, Offset + 1, TextY,  Value);

	if ((!bHasKeyboardFocus) || (!bCanEdit))
		bShowCaret = false;
	else
	{
		if ((GetLevel().TimeSeconds > LastDrawTime + 0.3) || (GetLevel().TimeSeconds < LastDrawTime))
		{
			LastDrawTime = GetLevel().TimeSeconds;
			bShowCaret = !bShowCaret;
		}
	}

	if (bShowCaret)
		ClipText(C, Offset + W - 1, TextY, "|");
}

function Close(optional bool bByParent)
{
	if (bChangePending)
	{
		bChangePending = false;
		Notify(DE_Change);
	}
	bKeyDown = false;
	Super.Close(bByParent);
}

function FocusOtherWindow(UWindowWindow W)
{
	if (bChangePending)
	{
		bChangePending = false;
		Notify(DE_Change);
	}

	if (NotifyOwner != None)
		NotifyOwner.FocusOtherWindow(W);
	else
		Super.FocusOtherWindow(W);
}

function KeyFocusEnter()
{
	if (bSelectOnFocus && !bHasKeyboardFocus)
		SelectAll();

	Super.KeyFocusEnter();
}

function DoubleClick(float X, float Y)
{
	Super.DoubleClick(X, Y);
	SelectAll();
}

function KeyFocusExit()
{
	bAllSelected = false;
	Super.KeyFocusExit();
}

