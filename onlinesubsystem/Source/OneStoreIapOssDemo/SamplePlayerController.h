// Copyright One store Co., Ltd.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "SamplePlayerController.generated.h"

class UUserWidget;

/**
 * Creates the store test widget on BeginPlay and puts input into UI mode.
 * L_CppOss uses this class as it is (the code-built UOssStoreTestScreen); L_BlueprintStock uses the Blueprint subclass
 * BP_StockPlayerController, which shows the Widget Blueprint WBP_StockNodesTest instead.
 */
UCLASS()
class ONESTOREIAPOSSDEMO_API ASamplePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ASamplePlayerController();

	/** Widget to show on BeginPlay. Default: UOssStoreTestScreen; a Blueprint subclass may pick another widget. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ONE store Sample")
	TSubclassOf<UUserWidget> StoreWidgetClass;

	UPROPERTY(BlueprintReadOnly, Category = "ONE store Sample")
	TObjectPtr<UUserWidget> StoreWidget;

protected:
	virtual void BeginPlay() override;
};
