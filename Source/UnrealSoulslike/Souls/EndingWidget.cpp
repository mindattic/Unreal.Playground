#include "EndingWidget.h"
#include "SoulsGameMode.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Fonts/CompositeFont.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "SoulsCreditsText.inl"

namespace
{
	// The HUD's gold and parchment (SoulsHUD.cpp).
	const FLinearColor EndingGold(0.78f, 0.66f, 0.42f);
	const FLinearColor EndingParchment(0.86f, 0.82f, 0.72f);

	bool IsEndingSkipKey(const FKey& Key)
	{
		// Named keys only: a drifting stick also arrives as key presses.
		return Key == EKeys::Escape || Key == EKeys::SpaceBar || Key == EKeys::Enter
			|| Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right;
	}
}

UEndingWidget::UEndingWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

void UEndingWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// Takes the mouse as well, so a click never reaches the game under it.
	SetVisibility(ESlateVisibility::Visible);
	SetCursor(EMouseCursor::None);

	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	// Clipped, so the lines that are off the screen aren't drawn.
	Canvas->SetClipping(EWidgetClipping::ClipToBounds);
	WidgetTree->RootWidget = Canvas;

	Shade = WidgetTree->ConstructWidget<UBorder>();
	Shade->SetBrush(FSlateColorBrush(FLinearColor::White));
	Shade->SetBrushColor(FLinearColor::Transparent);
	if (UCanvasPanelSlot* ShadeSlot = Canvas->AddChildToCanvas(Shade))
	{
		ShadeSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		ShadeSlot->SetOffsets(FMargin(0.f));
	}

	Credits = WidgetTree->ConstructWidget<UVerticalBox>();
	// Hidden still measures the text, ready for the roll.
	Credits->SetVisibility(ESlateVisibility::Hidden);
	if (UCanvasPanelSlot* CreditsSlot = Canvas->AddChildToCanvas(Credits))
	{
		CreditsSlot->SetAnchors(FAnchors(0.5f, 0.f));
		CreditsSlot->SetAlignment(FVector2D(0.5f, 0.f));
		CreditsSlot->SetPosition(FVector2D::ZeroVector);
		CreditsSlot->SetAutoSize(true);
	}

	SkipHint = WidgetTree->ConstructWidget<UTextBlock>();
	SkipHint->SetText(NSLOCTEXT("Souls", "EndingSkip", "Hold Esc / Space / A to skip"));
	SkipHint->SetColorAndOpacity(FSlateColor(EndingParchment));
	if (UCanvasPanelSlot* HintSlot = Canvas->AddChildToCanvas(SkipHint))
	{
		HintSlot->SetAnchors(FAnchors(1.f, 1.f));
		HintSlot->SetAlignment(FVector2D(1.f, 1.f));
		HintSlot->SetPosition(FVector2D(-48.f, -36.f));
		HintSlot->SetAutoSize(true);
	}

	// Titles in the HUD's Cinzel, read from the same staged .ttf. The body keeps the engine font: Cinzel has no
	// lower case, and the links' case matters.
	BodyFont = SkipHint->GetFont();
	BodyFont.Size = 20.f;
	EntryFont = BodyFont;
	EntryFont.Size = 22.f;
	HeadingFont = BodyFont;
	const FString FontFile = FPaths::ProjectContentDir() / TEXT("Souls/Fonts/Cinzel.ttf");
	if (FPaths::FileExists(FontFile))
	{
		const TSharedRef<const FCompositeFont> Cinzel = MakeShared<FStandaloneCompositeFont>(
			TEXT("Regular"), FontFile, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		HeadingFont = FSlateFontInfo(Cinzel, 36.f);
	}
	HeadingFont.Size = 36.f;
	SectionFont = HeadingFont;
	SectionFont.Size = 28.f;
	FSlateFontInfo HintFont = BodyFont;
	HintFont.Size = 16.f;
	SkipHint->SetFont(HintFont);

	for (const TCHAR* Markdown : SoulsCreditsFiles)
	{
		AddCreditsFile(Markdown);
	}
}

void UEndingWidget::AddCreditsFile(const FString& Markdown)
{
	TArray<FString> Lines;
	Markdown.ParseIntoArrayLines(Lines, false);
	FString Paragraph;
	TArray<FString> Columns;
	auto EndParagraph = [this, &Paragraph]()
	{
		if (!Paragraph.IsEmpty())
		{
			AddLine(Paragraph, BodyFont, EndingParchment, 14.f);
			Paragraph.Reset();
		}
	};
	for (FString& Line : Lines)
	{
		// Only the markup goes; every word, licence and link stays as written.
		Line.TrimStartAndEndInline();
		Line.ReplaceInline(TEXT("**"), TEXT(""));
		Line.ReplaceInline(TEXT("`"), TEXT(""));
		if (!Line.StartsWith(TEXT("|")))
		{
			Columns.Reset();
		}
		if (Line.IsEmpty())
		{
			EndParagraph();
		}
		else if (Line.StartsWith(TEXT("#")))
		{
			EndParagraph();
			const bool bFileTitle = !Line.StartsWith(TEXT("##"));
			while (Line.StartsWith(TEXT("#")))
			{
				Line.RightChopInline(1);
			}
			AddLine(Line.TrimStart(), bFileTitle ? HeadingFont : SectionFont, EndingGold, bFileTitle ? 110.f : 56.f);
		}
		else if (Line.StartsWith(TEXT("|")))
		{
			EndParagraph();
			TArray<FString> Cells;
			Line.RightChopInline(1);
			Line.RemoveFromEnd(TEXT("|"));
			Line.ParseIntoArray(Cells, TEXT("|"), false);
			for (FString& Cell : Cells)
			{
				Cell.TrimStartAndEndInline();
			}
			if (Columns.IsEmpty())
			{
				Columns = MoveTemp(Cells);
				continue;
			}
			if (Cells.IsEmpty() || Cells[0].StartsWith(TEXT("--")))
			{
				continue; // the rule under the column names
			}
			AddLine(Cells[0], EntryFont, EndingGold, 26.f);
			for (int32 Index = 1; Index < Cells.Num(); ++Index)
			{
				if (!Cells[Index].IsEmpty())
				{
					AddLine(Columns.IsValidIndex(Index) ? Columns[Index] + TEXT(": ") + Cells[Index] : Cells[Index],
						BodyFont, EndingParchment, 2.f);
				}
			}
		}
		else
		{
			if (Line.StartsWith(TEXT("- ")))
			{
				EndParagraph();
			}
			Paragraph += Paragraph.IsEmpty() ? Line : TEXT(" ") + Line;
		}
	}
	EndParagraph();
}

void UEndingWidget::AddLine(const FString& Line, const FSlateFontInfo& Font, const FLinearColor& Color, float SpaceAbove)
{
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
	Text->SetText(FText::FromString(Line));
	Text->SetFont(Font);
	Text->SetColorAndOpacity(FSlateColor(Color));
	Text->SetJustification(ETextJustify::Center);
	// A fixed width, not auto-wrap, which only wraps a line once it has been on screen.
	Text->SetWrapTextAt(ColumnWidth);
	if (UVerticalBoxSlot* TextSlot = Credits->AddChildToVerticalBox(Text))
	{
		TextSlot->SetHorizontalAlignment(HAlign_Center);
		TextSlot->SetPadding(FMargin(0.f, SpaceAbove, 0.f, 0.f));
	}
}

void UEndingWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bFinished)
	{
		return;
	}
	// Back from another window, the focus is on the viewport, which ignores input here.
	if (!HasKeyboardFocus() && FSlateApplication::Get().IsActive())
	{
		SetKeyboardFocus();
	}

	const float Delta = FMath::Min(InDeltaTime, 0.1f);
	Elapsed += Delta;
	HeldSeconds = HeldKey.IsValid() ? HeldSeconds + Delta : 0.f;
	const float Held = FMath::Clamp(HeldSeconds / SkipHoldSeconds, 0.f, 1.f);
	SkipHint->SetColorAndOpacity(FSlateColor(FMath::Lerp(EndingParchment.CopyWithNewOpacity(0.45f), EndingGold, Held)));
	Shade->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, FMath::Clamp((Elapsed - BannerSeconds) / FadeSeconds, 0.f, 1.f)));

	const float ScreenHeight = MyGeometry.GetLocalSize().Y;
	const float CreditsHeight = Credits->GetDesiredSize().Y;
	if (Elapsed > BannerSeconds + FadeSeconds && CreditsHeight > 0.f)
	{
		Scrolled += ScrollSpeed * Delta;
		Credits->SetRenderTranslation(FVector2D(0.f, ScreenHeight - Scrolled));
		Credits->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	if (Held >= 1.f || (CreditsHeight > 0.f && Scrolled > ScreenHeight + CreditsHeight))
	{
		Finish();
	}
}

void UEndingWidget::Finish()
{
	bFinished = true;
	// Black until the level has reloaded.
	Shade->SetBrushColor(FLinearColor::Black);
	Credits->SetVisibility(ESlateVisibility::Hidden);
	SkipHint->SetVisibility(ESlateVisibility::Hidden);
	if (ASoulsGameMode* GameMode = Cast<ASoulsGameMode>(UGameplayStatics::GetGameMode(this)))
	{
		GameMode->QuitToTitle();
	}
}

FReply UEndingWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// A key still held from the fight only repeats; skipping takes a new press.
	if (!InKeyEvent.IsRepeat() && !HeldKey.IsValid() && IsEndingSkipKey(InKeyEvent.GetKey()))
	{
		HeldKey = InKeyEvent.GetKey();
	}
	return FReply::Handled();
}

FReply UEndingWidget::NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == HeldKey)
	{
		HeldKey = FKey();
	}
	return FReply::Handled();
}

void UEndingWidget::NativeOnFocusLost(const FFocusEvent& InFocusEvent)
{
	// The key's release would go somewhere else.
	HeldKey = FKey();
	Super::NativeOnFocusLost(InFocusEvent);
}
