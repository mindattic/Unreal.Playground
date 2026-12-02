#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TitleScreenWidget.generated.h"

class UButton;

// The title screen's New Game / Quit buttons (UNR-T142/T186). The buttons themselves are drawn by a
// WBP_TitleScreen Blueprint subclass (editor/content work, not done here); BindWidgetOptional means this
// still compiles and runs with no visuals bound yet.
UCLASS(abstract)
class UNREALSOULSLIKE_API UTitleScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UButton> NewGameButton;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UButton> QuitButton;

protected:
	virtual void NativeOnInitialized() override;

private:
	UFUNCTION()
	void HandleNewGameClicked();

	UFUNCTION()
	void HandleQuitClicked();
};
