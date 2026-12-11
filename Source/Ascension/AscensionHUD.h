// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "CombatTargetComponent.h"
#include "GameFramework/HUD.h"
#include "AscensionHUD.generated.h"

class AActor;
class USoundBase;

/**
 * Draws the center crosshair, grapple prompt, loot prompt, ammo readout,
 * player HP bar, damage vignette, hitmarkers, boss health/phase bar, and status banners.
 */
UCLASS()
class ASCENSION_API AAscensionHUD : public AHUD
{
	GENERATED_BODY()

public:
	AAscensionHUD();

	virtual void DrawHUD() override;

	UFUNCTION(BlueprintCallable, Category="HUD|Combat")
	void TriggerHitmarker(ECombatHitResult HitResult, bool bWasKill);

	UFUNCTION(BlueprintCallable, Category="HUD|Combat")
	void TriggerDamageFlash(float Intensity = 1.0f);

	UFUNCTION(BlueprintCallable, Category="HUD|Boss")
	void SetTrackedBoss(AActor* Boss, const FText& BossName, float Phase2ThresholdPct = 0.5f);

	UFUNCTION(BlueprintCallable, Category="HUD|Boss")
	void UpdateBossHealth(float CurrentHP, float MaxHP, int32 Phase, const FText& StatusText);

	UFUNCTION(BlueprintCallable, Category="HUD|Boss")
	void ClearTrackedBoss();

	UFUNCTION(BlueprintCallable, Category="HUD|State")
	void SetDemoComplete(bool bComplete);

	UFUNCTION(BlueprintPure, Category="HUD|State")
	bool IsDemoComplete() const { return bDemoComplete; }

	UFUNCTION(BlueprintCallable, Category="HUD|State")
	void ShowCheckpointNotification(const FText& Message, float Duration = 2.2f);

	UFUNCTION(BlueprintCallable, Category="HUD|Cinematic")
	void SetCinematicRevealMode(bool bEnabled, const FText& TitleText = FText::GetEmpty(), const FText& SubtitleText = FText::GetEmpty());

	UFUNCTION(BlueprintPure, Category="HUD|Cinematic")
	bool IsCinematicRevealActive() const { return bCinematicRevealActive; }

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="HUD|Audio")
	TObjectPtr<USoundBase> NormalHitSFX = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="HUD|Audio")
	TObjectPtr<USoundBase> WeakPointCritSFX = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="HUD|Audio")
	TObjectPtr<USoundBase> ArmorDeflectSFX = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="HUD|Audio")
	TObjectPtr<USoundBase> KillConfirmSFX = nullptr;

private:
	void DrawDamageVignette(float ClipX, float ClipY, float WorldTime);
	void DrawHitmarker(float CenterX, float CenterY, float WorldTime);
	void DrawPlayerHealthBar(float ClipX, float ClipY, float CurrentHP, float MaxHP, float DeltaTime, float WorldTime);
	void DrawBossHealthBar(float ClipX);
	void DrawCinematicLetterbox(float ClipX, float ClipY);
	void DrawCenteredBanner(float ClipX, float ClipY, const FString& Title, const FLinearColor& AccentColor);

	// Hitmarker state
	ECombatHitResult LastHitResult = ECombatHitResult::Normal;
	bool bLastHitWasKill = false;
	float HitmarkerStartTime = -100.0f;
	float HitmarkerDuration = 0.20f;

	// Damage flash vignette state
	float DamageFlashStartTime = -100.0f;
	float DamageFlashDuration = 0.40f;
	float DamageFlashIntensity = 0.0f;

	// Delayed HP trail state
	float DisplayedTrailHealth = -1.0f;
	float TrailHoldEndTime = 0.0f;
	float LastObservedHealth = -1.0f;

	// Boss bar state
	TWeakObjectPtr<AActor> TrackedBossActor;
	FText TrackedBossName;
	FText TrackedBossStatusText;
	float BossCurrentHP = 0.0f;
	float BossMaxHP = 100.0f;
	float BossPhase2ThresholdPct = 0.5f;
	int32 BossPhase = 1;

	// Checkpoint notification state
	FText CheckpointMessage;
	double CheckpointNotificationStartRealTime = -100.0;
	float CheckpointNotificationDuration = 2.2f;

	// Cinematic boss reveal letterbox state
	bool bCinematicRevealActive = false;
	FText CinematicTitleText;
	FText CinematicSubtitleText;
	float CinematicBarAlpha = 0.0f;
	float CinematicRevealElapsed = 0.0f;
	float BossBarRevealAlpha = 1.0f;

	bool bDemoComplete = false;
};
