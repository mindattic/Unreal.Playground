#include "TitleScreenWidget.h"
#include "SoulsGameMode.h"
#include "Components/Button.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

void UTitleScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (NewGameButton)
	{
		NewGameButton->OnClicked.AddDynamic(this, &UTitleScreenWidget::HandleNewGameClicked);
	}
	if (QuitButton)
	{
		QuitButton->OnClicked.AddDynamic(this, &UTitleScreenWidget::HandleQuitClicked);
	}
}

void UTitleScreenWidget::HandleNewGameClicked()
{
	if (ASoulsGameMode* GameMode = Cast<ASoulsGameMode>(UGameplayStatics::GetGameMode(this)))
	{
		GameMode->StartNewGame();
	}
}

void UTitleScreenWidget::HandleQuitClicked()
{
	UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false);
}
