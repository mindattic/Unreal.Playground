#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "EndingWidget.generated.h"

class UBorder;
class UTextBlock;
class UVerticalBox;

// The ending's fade to black and credits roll (UNR-T144), laid out in C++ like UPauseMenuWidget. ASoulsGameMode
// shows it over the paused island once both bosses are felled. It stays clear while the HUD draws the closing
// banner, then rolls the text of every SourceArt CREDITS file and hands back to the game mode, which returns to
// the title screen. Holding Esc, Space, Enter, or A, B or Start on a pad, skips it.
UCLASS()
class UNREALSOULSLIKE_API UEndingWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UEndingWidget(const FObjectInitializer& ObjectInitializer);

	// How long to stay clear for the closing banner.
	void SetBannerSeconds(float Seconds) { BannerSeconds = Seconds; }

	UPROPERTY(EditDefaultsOnly, Category = "Ending", meta = (ClampMin = 0.1))
	float FadeSeconds = 2.f;

	// Height units a second; the screen is 1080 units high.
	UPROPERTY(EditDefaultsOnly, Category = "Ending", meta = (ClampMin = 10))
	float ScrollSpeed = 110.f;

	UPROPERTY(EditDefaultsOnly, Category = "Ending", meta = (ClampMin = 0.1))
	float SkipHoldSeconds = 1.2f;

	UPROPERTY(EditDefaultsOnly, Category = "Ending", meta = (ClampMin = 200))
	float ColumnWidth = 1300.f;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual void NativeOnFocusLost(const FFocusEvent& InFocusEvent) override;

private:
	// One CREDITS file: headings, paragraphs, and each table row as its first cell over "Column: value" lines.
	void AddCreditsFile(const FString& Markdown);
	void AddLine(const FString& Line, const FSlateFontInfo& Font, const FLinearColor& Color, float SpaceAbove);
	void Finish();

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Shade;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Credits;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SkipHint;

	FSlateFontInfo HeadingFont;
	FSlateFontInfo SectionFont;
	FSlateFontInfo EntryFont;
	FSlateFontInfo BodyFont;

	float BannerSeconds = 0.f;
	float Elapsed = 0.f;
	float Scrolled = 0.f;
	FKey HeldKey;
	float HeldSeconds = 0.f;
	bool bFinished = false;
};
