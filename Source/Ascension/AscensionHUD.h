// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "CombatTargetComponent.h"
#include "GameFramework/HUD.h"
#include "AscensionHUD.generated.h"

class AActor;
class AAscensionCharacter;
class UParkourMovementComponent;
class USoundBase;
class UWeaponSwapComponent;

/**
 * Modern sci-fi custom vector HUD drawing dynamic state-aware crosshairs, angled hitmarkers,
 * bottom-center parkour speedometer & telemetry, chamfered vitality & weapon cards,
 * world-projected rotating grapple lock brackets, contextual tutorial cards, zone toasts,
 * cinematic boss reveal letterbox bars, obsidian boss phase health bar, and run-stats summary screens.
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
	void ShowCheckpointNotification(const FText& Message, float Duration = 2.4f);

	UFUNCTION(BlueprintCallable, Category="HUD|Tutorial")
	void ShowTutorialPrompt(
		FName TutorialId,
		const FText& KeycapText,
		const FText& ActionTitle,
		const FText& SubText = FText::GetEmpty(),
		float AutoDismissDuration = 7.5f);

	UFUNCTION(BlueprintCallable, Category="HUD|Tutorial")
	bool DismissTutorialPrompt(FName TutorialId = NAME_None);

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
	// Vector drawing primitives
	void DrawChamferedPanel(
		float X,
		float Y,
		float W,
		float H,
		float Cut,
		const FLinearColor& FillColor,
		const FLinearColor& BorderColor,
		float BorderThickness = 1.5f);

	void DrawDiamondShape(
		float CX,
		float CY,
		float Radius,
		bool bFilled,
		const FLinearColor& Color,
		float OutlineThickness = 1.6f);

	void DrawKeycapBadge(
		float X,
		float Y,
		const FString& KeyText,
		const FString& LabelText,
		const FLinearColor& AccentColor,
		float Alpha = 1.0f,
		float FillFraction = 1.0f);

	// HUD sections
	void DrawRadialSpeedLines(float ClipX, float ClipY, float SpeedCmS, bool bGrappling, float RealTime);
	void DrawDamageVignette(float ClipX, float ClipY, float HealthFrac, float WorldTime);
	void DrawDynamicCrosshair(
		float CenterX,
		float CenterY,
		const AAscensionCharacter* Character,
		const UParkourMovementComponent* ParkourComp,
		const UWeaponSwapComponent* WeaponSwapComp,
		bool bCanGrapple,
		bool bIsConnecting,
		bool bIsGrappling,
		float SafeDelta);
	void DrawHitmarker(float CenterX, float CenterY, float WorldTime);
	void DrawGrappleLockBracket(
		float ClipX,
		float ClipY,
		float CenterX,
		float CenterY,
		const UParkourMovementComponent* ParkourComp,
		bool bCanGrapple,
		bool bIsConnecting,
		bool bIsGrappling,
		float RealTime);
	void DrawLootPromptCard(float CenterX, float CenterY, const FString& WeaponName, bool bGrapplePromptVisible, float RealTime);
	void DrawParkourTelemetryPod(
		float ClipX,
		float ClipY,
		const AAscensionCharacter* Character,
		const UParkourMovementComponent* ParkourComp,
		float SafeDelta);
	void DrawPlayerVitalityCard(float ClipX, float ClipY, float CurrentHP, float MaxHP, float DeltaTime, float WorldTime);
	void DrawWeaponAbilityCard(
		float ClipX,
		float ClipY,
		const AAscensionCharacter* Character,
		const UWeaponSwapComponent* WeaponSwapComp,
		float RealTime);
	void DrawTutorialPromptBanner(float ClipX, float ClipY, float RealTime, float SafeDelta);
	void DrawZoneCheckpointToast(float ClipX, float RealTime);
	void DrawBossHealthBar(float ClipX, float SafeDelta, float RealTime);
	void DrawCinematicLetterbox(float ClipX, float ClipY);
	void DrawDeathOverlay(float ClipX, float ClipY, float RealTime);
	void DrawDemoCompleteStatsOverlay(float ClipX, float ClipY, const AAscensionCharacter* Character, float RealTime);

	// Hitmarker state
	ECombatHitResult LastHitResult = ECombatHitResult::Normal;
	bool bLastHitWasKill = false;
	float HitmarkerStartTime = -100.0f;
	float HitmarkerDuration = 0.20f;

	// Crosshair & speed smoothing
	float SmoothedCrosshairGap = 6.0f;
	float SmoothedSpeedRatio = 0.0f;
	float SmoothedSpeedLinesAlpha = 0.0f;

	// Damage flash vignette state
	float DamageFlashStartTime = -100.0f;
	float DamageFlashDuration = 0.42f;
	float DamageFlashIntensity = 0.0f;

	// Delayed Player HP trail state
	float DisplayedTrailHealth = -1.0f;
	float TrailHoldEndTime = 0.0f;
	float LastObservedHealth = -1.0f;

	// Boss bar state
	TWeakObjectPtr<AActor> TrackedBossActor;
	FText TrackedBossName;
	FText TrackedBossStatusText;
	float BossCurrentHP = 0.0f;
	float BossMaxHP = 100.0f;
	float BossDisplayedTrailHP = -1.0f;
	float BossTrailHoldEndTime = 0.0f;
	float BossLastObservedHP = -1.0f;
	float BossPhase2ThresholdPct = 0.5f;
	int32 BossPhase = 1;

	// Zone / Checkpoint toast state
	FText CheckpointMessage;
	double CheckpointNotificationStartRealTime = -100.0;
	float CheckpointNotificationDuration = 2.4f;

	// Tutorial prompt banner state
	bool bTutorialPromptDesired = false;
	FName ActiveTutorialId = NAME_None;
	FText TutorialKeycapText;
	FText TutorialTitleText;
	FText TutorialSubText;
	double TutorialPromptStartRealTime = -100.0;
	float TutorialAutoDismissDuration = 7.5f;
	float TutorialBannerAlpha = 0.0f;

	// Cinematic boss reveal letterbox state
	bool bCinematicRevealActive = false;
	FText CinematicTitleText;
	FText CinematicSubtitleText;
	float CinematicBarAlpha = 0.0f;
	float CinematicRevealElapsed = 0.0f;
	float BossBarRevealAlpha = 1.0f;

	bool bDemoComplete = false;
};
