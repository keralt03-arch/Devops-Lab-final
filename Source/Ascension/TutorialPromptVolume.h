// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TutorialPromptVolume.generated.h"

class UBoxComponent;
class UPrimitiveComponent;
class USceneComponent;
class USoundBase;
struct FHitResult;

/**
 * Contextual non-intrusive tutorial prompt and optional zone-announcement trigger volume.
 * Displays keycap + action cues on AAscensionHUD when entered and auto-dismisses on exit or timeout.
 */
UCLASS(Blueprintable)
class ASCENSION_API ATutorialPromptVolume : public AActor
{
	GENERATED_BODY()

public:
	ATutorialPromptVolume();

	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tutorial")
	FName TutorialId = FName(TEXT("TUT_Default"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tutorial")
	FText KeycapText = FText::FromString(TEXT("[SPACE]"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tutorial")
	FText ActionTitle = FText::FromString(TEXT("JUMP"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tutorial")
	FText SubText = FText::GetEmpty();

	/** Optional zone toast shown once when entering a new facility zone (e.g. ZONE 03 - WALL-RUN CANYON). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tutorial|Zone")
	FText ZoneToastText = FText::GetEmpty();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tutorial")
	bool bDismissOnExit = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tutorial")
	bool bTriggerOnce = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tutorial", meta=(ClampMin="0.5", Units="s"))
	float AutoDismissDuration = 7.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tutorial|Audio")
	TObjectPtr<USoundBase> PromptPingSFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Tutorial|Audio")
	TObjectPtr<USoundBase> PromptCompleteSFX = nullptr;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Tutorial")
	bool bHasTriggered = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Tutorial")
	bool bZoneToastShown = false;

protected:
	UFUNCTION()
	void HandleBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION()
	void HandleEndOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Tutorial|Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Tutorial|Components")
	TObjectPtr<UBoxComponent> TriggerBox;
};
