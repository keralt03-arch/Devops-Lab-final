// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CheckpointTriggerVolume.generated.h"

class AAscensionBossBase;
class UArrowComponent;
class UBoxComponent;
class UNiagaraSystem;
class UPrimitiveComponent;
class USceneComponent;
class USoundBase;
struct FHitResult;

/**
 * Lightweight checkpoint and optional boss-encounter trigger volume.
 * Updates the overlapping player's respawn transform without blocking weapon or grapple traces.
 */
UCLASS(Blueprintable)
class ASCENSION_API ACheckpointTriggerVolume : public AActor
{
	GENERATED_BODY()

public:
	ACheckpointTriggerVolume();

	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Checkpoint")
	bool bTriggerOnce = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Checkpoint")
	bool bHasTriggered = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Checkpoint|Boss")
	bool bTriggerBossEncounter = false;

	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="Checkpoint|Boss", meta=(EditCondition="bTriggerBossEncounter"))
	TObjectPtr<AAscensionBossBase> BossToActivate = nullptr;

	/** When true, overlapping this trigger immediately respawns the player at their last saved checkpoint (for chasm/pit hazards). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Checkpoint|Hazard")
	bool bRespawnOnOverlap = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Checkpoint|UI")
	bool bShowHUDConfirmation = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Checkpoint|UI", meta=(EditCondition="bShowHUDConfirmation"))
	FText CheckpointConfirmationText = NSLOCTEXT("Ascension", "CheckpointReached", "CHECKPOINT REACHED");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Checkpoint|VFX")
	TObjectPtr<UNiagaraSystem> ActivationBurstVFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Checkpoint|Audio")
	TObjectPtr<USoundBase> ActivationChimeSFX = nullptr;

protected:
	UFUNCTION()
	void HandleTriggerBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Checkpoint|Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Checkpoint|Components")
	TObjectPtr<UBoxComponent> TriggerBox;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Checkpoint|Components")
	TObjectPtr<USceneComponent> RespawnPoint;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Checkpoint|Components")
	TObjectPtr<UArrowComponent> RespawnDirectionArrow;

private:
	double LastTriggerTime = -100.0;
};
