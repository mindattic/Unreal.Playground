#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PauseMenuWidget.generated.h"

class UButton;
class UTextBlock;
class UVerticalBox;

// The pause menu (UNR-T143): Resume, Rest at last Site of Grace, Quit to title, Quit game. Wired like
// UTitleScreenWidget, with buttons a Blueprint subclass may bind; with none bound it lays out its own, so
// it works without any editor content. Opened and closed by ASoulsGameMode.
UCLASS()
class UNREALSOULSLIKE_API UPauseMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPauseMenuWidget(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UButton> ResumeButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UButton> RestButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UButton> QuitToTitleButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UButton> QuitButton;

	// Greyed out, and skipped by the pad, when there is no grace to go back to.
	void SetRestEnabled(bool bEnabled);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void BuildDefaultLayout();
	UButton* AddMenuButton(UVerticalBox* Box, const FText& Label);

	UFUNCTION()
	void HandleResumeClicked();

	UFUNCTION()
	void HandleRestClicked();

	UFUNCTION()
	void HandleQuitToTitleClicked();

	UFUNCTION()
	void HandleQuitClicked();

	// The mouse moves the same selection the pad does, so only one button is ever lit.
	UFUNCTION()
	void HandleButtonHovered();

	// The buttons and labels of the built-in layout, index for index; empty when a Blueprint drew the menu.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UButton>> MenuButtons;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> MenuLabels;
};
