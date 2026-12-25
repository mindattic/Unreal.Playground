#include "PauseMenuWidget.h"
#include "SoulsGameMode.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Fonts/CompositeFont.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/Paths.h"
#include "Styling/SlateTypes.h"

namespace
{
	// The HUD's gold and parchment (SoulsHUD.cpp).
	const FLinearColor PauseGold(0.78f, 0.66f, 0.42f);
	const FLinearColor PauseParchment(0.86f, 0.82f, 0.72f);
	const FLinearColor PauseDisabled(0.86f, 0.82f, 0.72f, 0.3f);
	const FLinearColor PauseButtonIdle(0.f, 0.f, 0.f, 0.35f);
	const FLinearColor PauseButtonSelected(0.78f, 0.66f, 0.42f, 0.3f);

	void SetPauseFont(UTextBlock* Text, float Size)
	{
		// The HUD's Cinzel, read from the same staged .ttf; the engine font otherwise.
		const FString FontFile = FPaths::ProjectContentDir() / TEXT("Souls/Fonts/Cinzel.ttf");
		if (FPaths::FileExists(FontFile))
		{
			const TSharedRef<const FCompositeFont> Cinzel = MakeShared<FStandaloneCompositeFont>(
				TEXT("Regular"), FontFile, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
			Text->SetFont(FSlateFontInfo(Cinzel, Size));
			return;
		}
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = Size;
		Text->SetFont(Font);
	}
}

UPauseMenuWidget::UPauseMenuWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

void UPauseMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	if (ResumeButton)
	{
		ResumeButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleResumeClicked);
	}
	if (RestButton)
	{
		RestButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleRestClicked);
	}
	if (QuitToTitleButton)
	{
		QuitToTitleButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleQuitToTitleClicked);
	}
	if (QuitButton)
	{
		QuitButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleQuitClicked);
	}
}

void UPauseMenuWidget::BuildDefaultLayout()
{
	UBorder* Shade = WidgetTree->ConstructWidget<UBorder>();
	Shade->SetBrush(FSlateColorBrush(FLinearColor::White));
	Shade->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.62f));
	Shade->SetHorizontalAlignment(HAlign_Center);
	Shade->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Shade;

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	// Up from the first button goes to the last and back; left and right stay put.
	Box->SetNavigationRuleBase(EUINavigation::Up, EUINavigationRule::Wrap);
	Box->SetNavigationRuleBase(EUINavigation::Down, EUINavigationRule::Wrap);
	Box->SetNavigationRuleBase(EUINavigation::Left, EUINavigationRule::Stop);
	Box->SetNavigationRuleBase(EUINavigation::Right, EUINavigationRule::Stop);
	Shade->SetContent(Box);

	UTextBlock* Heading = WidgetTree->ConstructWidget<UTextBlock>();
	Heading->SetText(NSLOCTEXT("Souls", "Paused", "PAUSED"));
	Heading->SetColorAndOpacity(FSlateColor(PauseGold));
	SetPauseFont(Heading, 48.f);
	if (UVerticalBoxSlot* HeadingSlot = Box->AddChildToVerticalBox(Heading))
	{
		HeadingSlot->SetHorizontalAlignment(HAlign_Center);
		HeadingSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 36.f));
	}

	ResumeButton = AddMenuButton(Box, NSLOCTEXT("Souls", "PauseResume", "Resume"));
	RestButton = AddMenuButton(Box, NSLOCTEXT("Souls", "PauseRest", "Rest at last Site of Grace"));
	QuitToTitleButton = AddMenuButton(Box, NSLOCTEXT("Souls", "PauseQuitToTitle", "Quit to title"));
	QuitButton = AddMenuButton(Box, NSLOCTEXT("Souls", "PauseQuitGame", "Quit game"));
}

UButton* UPauseMenuWidget::AddMenuButton(UVerticalBox* Box, const FText& Label)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>();
	// One flat brush for every state; NativeTick lights the selected button.
	const FSlateColorBrush Flat(FLinearColor::White);
	FButtonStyle Style;
	Style.SetNormal(Flat).SetHovered(Flat).SetPressed(Flat).SetDisabled(Flat);
	Button->SetStyle(Style);
	Button->SetBackgroundColor(PauseButtonIdle);
	Button->OnHovered.AddDynamic(this, &UPauseMenuWidget::HandleButtonHovered);

	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
	Text->SetText(Label);
	Text->SetColorAndOpacity(FSlateColor(PauseParchment));
	SetPauseFont(Text, 24.f);
	if (UButtonSlot* TextSlot = Cast<UButtonSlot>(Button->AddChild(Text)))
	{
		TextSlot->SetHorizontalAlignment(HAlign_Center);
		TextSlot->SetPadding(FMargin(48.f, 12.f));
	}
	if (UVerticalBoxSlot* ButtonSlot = Box->AddChildToVerticalBox(Button))
	{
		ButtonSlot->SetHorizontalAlignment(HAlign_Fill);
		ButtonSlot->SetPadding(FMargin(0.f, 5.f));
	}
	MenuButtons.Add(Button);
	MenuLabels.Add(Text);
	return Button;
}

void UPauseMenuWidget::SetRestEnabled(bool bEnabled)
{
	if (RestButton)
	{
		RestButton->SetIsEnabled(bEnabled);
	}
}

void UPauseMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// The menu itself holds the focus when it opens and after a click beside the buttons: hand it to Resume.
	if (ResumeButton && HasKeyboardFocus())
	{
		ResumeButton->SetKeyboardFocus();
	}
	for (int32 Index = 0; Index < MenuButtons.Num(); ++Index)
	{
		const bool bEnabled = MenuButtons[Index]->GetIsEnabled();
		const bool bSelected = bEnabled && MenuButtons[Index]->HasKeyboardFocus();
		MenuButtons[Index]->SetBackgroundColor(bSelected ? PauseButtonSelected : PauseButtonIdle);
		MenuLabels[Index]->SetColorAndOpacity(FSlateColor(!bEnabled ? PauseDisabled : bSelected ? PauseGold : PauseParchment));
	}
}

FReply UPauseMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right)
	{
		// Still held from opening the menu, it repeats; only a new press closes.
		if (!InKeyEvent.IsRepeat())
		{
			HandleResumeClicked();
		}
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UPauseMenuWidget::HandleButtonHovered()
{
	for (UButton* Button : MenuButtons)
	{
		if (Button->IsHovered() && Button->GetIsEnabled())
		{
			Button->SetKeyboardFocus();
			return;
		}
	}
}

void UPauseMenuWidget::HandleResumeClicked()
{
	if (ASoulsGameMode* GameMode = Cast<ASoulsGameMode>(UGameplayStatics::GetGameMode(this)))
	{
		GameMode->ClosePauseMenu();
	}
}

void UPauseMenuWidget::HandleRestClicked()
{
	if (ASoulsGameMode* GameMode = Cast<ASoulsGameMode>(UGameplayStatics::GetGameMode(this)))
	{
		GameMode->RestAtLastGrace();
	}
}

void UPauseMenuWidget::HandleQuitToTitleClicked()
{
	if (ASoulsGameMode* GameMode = Cast<ASoulsGameMode>(UGameplayStatics::GetGameMode(this)))
	{
		GameMode->QuitToTitle();
	}
}

void UPauseMenuWidget::HandleQuitClicked()
{
	UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false);
}
