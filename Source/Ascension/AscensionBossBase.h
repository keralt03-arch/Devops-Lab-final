// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "AscensionBossBase.generated.h"

class AController;
class ASkyDroneEnemy;
class UAudioComponent;
class UCombatTargetComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UNiagaraComponent;
class UNiagaraSystem;
class USceneComponent;
class USoundBase;
class UStaticMeshComponent;
struct FDamageEvent;

UENUM(BlueprintType)
enum class EBossState : uint8
{
	Dormant            UMETA(DisplayName="Dormant"),
	IntroReveal        UMETA(DisplayName="Intro Reveal"),
	IdleRecover        UMETA(DisplayName="Idle Recover"),
	TelegraphShockwave UMETA(DisplayName="Telegraph Shockwave"),
	ShockwaveActive    UMETA(DisplayName="Shockwave Active"),
	TelegraphBeam      UMETA(DisplayName="Telegraph Beam"),
	BeamSweepActive    UMETA(DisplayName="Beam Sweep Active"),
	PhaseTransition    UMETA(DisplayName="Phase Transition"),
	Defeated           UMETA(DisplayName="Defeated")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnBossEncounterStartedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBossPhaseChangedSignature, int32, NewPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnBossDefeatedSignature);

/**
 * Multi-part parkour-focused boss featuring armored body deflection (0.1x),
 * flanking shoulder weak points (2.0x), a Phase 2 top core (2.5x), 3 telegraphed
 * attacks countered by jumping/wall-running/sliding/cover, and aerial drone adds.
 */
UCLASS(Blueprintable)
class ASCENSION_API AAscensionBossBase : public AActor
{
	GENERATED_BODY()

public:
	AAscensionBossBase();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	UFUNCTION(BlueprintCallable, Category="Boss|Encounter")
	void StartBossEncounter();

	UFUNCTION(BlueprintCallable, Category="Boss|Encounter")
	void ResetBoss();

	UFUNCTION(BlueprintCallable, Category="Boss|Encounter")
	void ResetBossForFullReplay();

	UFUNCTION(BlueprintCallable, Category="Boss|Encounter")
	void SkipIntroReveal();

	UFUNCTION(BlueprintPure, Category="Boss|State")
	EBossState GetBossState() const { return CurrentState; }

	UFUNCTION(BlueprintPure, Category="Boss|State")
	bool IsEncounterActive() const { return CurrentState != EBossState::Dormant && CurrentState != EBossState::Defeated; }

	UFUNCTION(BlueprintPure, Category="Boss|State")
	bool IsInvulnerable() const
	{
		return CurrentState == EBossState::Dormant
			|| CurrentState == EBossState::IntroReveal
			|| CurrentState == EBossState::Defeated
			|| (bInvulnerableDuringPhaseTransition && CurrentState == EBossState::PhaseTransition);
	}

	UFUNCTION(BlueprintPure, Category="Boss|State")
	bool HasPlayedIntro() const { return bHasPlayedIntro; }

	UFUNCTION(BlueprintPure, Category="Boss|State")
	bool IsDefeated() const { return CurrentState == EBossState::Defeated; }

	UFUNCTION(BlueprintPure, Category="Boss|State")
	float GetCurrentHealth() const { return CurrentHealth; }

	UFUNCTION(BlueprintPure, Category="Boss|State")
	float GetMaxHealth() const { return MaxHealth; }

	UFUNCTION(BlueprintPure, Category="Boss|State")
	int32 GetCurrentPhase() const { return CurrentPhase; }

	UFUNCTION(BlueprintPure, Category="Boss|State")
	bool IsTopCoreExposed() const { return bTopCoreExposed; }

	UPROPERTY(BlueprintAssignable, Category="Boss|Events")
	FOnBossEncounterStartedSignature OnBossEncounterStarted;

	UPROPERTY(BlueprintAssignable, Category="Boss|Events")
	FOnBossPhaseChangedSignature OnBossPhaseChanged;

	UPROPERTY(BlueprintAssignable, Category="Boss|Events")
	FOnBossDefeatedSignature OnBossDefeated;

	// --- Identity & Health ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Identity")
	FText BossDisplayName = NSLOCTEXT("Ascension", "DemoBossName", "AEGIS CONSTRUCT");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Identity")
	FText BossSubtitleText = NSLOCTEXT("Ascension", "DemoBossSubtitle", "APEX FACILITY GUARDIAN");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Health", meta=(ClampMin="100.0"))
	float MaxHealth = 1200.0f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Boss|Health")
	float CurrentHealth = 1200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Health", meta=(ClampMin="0.1", ClampMax="0.9"))
	float Phase2HealthFraction = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Health")
	bool bInvulnerableDuringPhaseTransition = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Encounter")
	bool bStartDormant = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Intro", meta=(ClampMin="1.0", Units="s"))
	float IntroRevealDuration = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Intro", meta=(ClampMin="0.2", Units="s"))
	float IntroMinSkipTime = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Intro", meta=(ClampMin="0.3", Units="s"))
	float IntroPostRevealGraceDuration = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Intro", meta=(ClampMin="100.0", Units="cm"))
	float IntroSubmergeDepth = 420.0f;

	// --- Tracking & Cadence ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Movement", meta=(ClampMin="0.0"))
	float YawTrackSpeedDegPerSec = 38.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Cadence", meta=(ClampMin="0.2", Units="s"))
	float IdleRecoverDuration = 1.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Cadence", meta=(ClampMin="1.0", ClampMax="2.0"))
	float Phase2CadenceMultiplier = 1.25f;

	// --- Attack 1: Expanding Ground Shockwave ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Attack|Shockwave", meta=(ClampMin="0.2", Units="s"))
	float TelegraphShockwaveDuration = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Attack|Shockwave", meta=(ClampMin="1.0"))
	float ShockwaveDamage = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Attack|Shockwave", meta=(ClampMin="10.0", Units="cm"))
	float ShockwaveDamageHeight = 95.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Attack|Shockwave", meta=(ClampMin="100.0", Units="cm"))
	float ShockwaveMaxRadius = 2200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Attack|Shockwave", meta=(ClampMin="100.0"))
	float ShockwaveExpandSpeed = 1250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Attack|Shockwave", meta=(ClampMin="15.0", Units="cm"))
	float ShockwaveRingHalfThickness = 65.0f;

	// --- Attack 2: Telegraphed Sweeping Beam ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Attack|Beam", meta=(ClampMin="0.2", Units="s"))
	float TelegraphBeamDuration = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Attack|Beam", meta=(ClampMin="0.3", Units="s"))
	float BeamSweepDuration = 1.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Attack|Beam", meta=(ClampMin="20.0", ClampMax="180.0", Units="deg"))
	float BeamSweepArcDeg = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Attack|Beam", meta=(ClampMin="1.0"))
	float BeamDamage = 20.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Attack|Beam", meta=(ClampMin="60.0", Units="cm"))
	float BeamHeightAboveFloor = 148.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Attack|Beam", meta=(ClampMin="8.0", Units="cm"))
	float BeamHitHalfRadius = 26.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Attack|Beam", meta=(ClampMin="200.0", Units="cm"))
	float BeamMaxRange = 2800.0f;

	// --- Attack 3: Phase 2 Transition & Aerial Drones ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Phase2", meta=(ClampMin="0.4", Units="s"))
	float PhaseTransitionDuration = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Phase2", meta=(ClampMin="100.0", Units="cm"))
	float PhaseTransitionPushbackRadius = 650.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Phase2", meta=(ClampMin="0.0"))
	float PhaseTransitionPushbackImpulse = 950.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Phase2")
	TSubclassOf<ASkyDroneEnemy> DroneSpawnClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Phase2")
	TArray<FVector> Phase2DroneOffsets;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Phase2", meta=(ClampMin="1.0", Units="s"))
	float DroneReplenishInterval = 9.0f;

	// --- Visuals & Audio ---

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Visuals")
	TObjectPtr<UMaterialInterface> ArmorPlateMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Visuals")
	TObjectPtr<UMaterialInterface> WeakPointBaseMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Visuals")
	TObjectPtr<UMaterialInterface> HazardEffectBaseMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Visuals", meta=(ClampMin="0.5"))
	float WeakPointGlowIntensity = 2.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Visuals", meta=(ClampMin="0.02", Units="s"))
	float HitFlashDuration = 0.14f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|VFX")
	TObjectPtr<UNiagaraSystem> PhaseShiftVFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|VFX")
	TObjectPtr<UNiagaraSystem> DefeatVFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|VFX")
	TObjectPtr<UNiagaraSystem> IntroSteamVFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|VFX")
	TObjectPtr<UNiagaraSystem> ThrusterPlumeVFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|VFX")
	TObjectPtr<UNiagaraSystem> ShockwaveWakeVFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|VFX")
	TObjectPtr<UNiagaraSystem> BeamScorchVFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|VFX")
	TObjectPtr<UNiagaraSystem> CritFlareVFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|VFX")
	TObjectPtr<UNiagaraSystem> ArmorDeflectVFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|VFX")
	TObjectPtr<UNiagaraSystem> DamageSmokeVFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Audio")
	TObjectPtr<USoundBase> ShockwaveSFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Audio")
	TObjectPtr<USoundBase> ShockwaveChargeSFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Audio")
	TObjectPtr<USoundBase> BeamTargetSirenSFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Audio")
	TObjectPtr<USoundBase> BeamFireSFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Audio")
	TObjectPtr<USoundBase> BeamHumSFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Audio")
	TObjectPtr<USoundBase> PhaseShiftSFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Audio")
	TObjectPtr<USoundBase> PetalHydraulicSFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Audio")
	TObjectPtr<USoundBase> DefeatSFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Audio")
	TObjectPtr<USoundBase> IntroRiseSFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Audio")
	TObjectPtr<USoundBase> IntroArrivalSFX = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Boss|Audio")
	TObjectPtr<USoundBase> VictoryFanfareSFX = nullptr;

protected:
	void EnterState(EBossState NewState);
	void FinishIntroReveal();
	void UpdateYawTracking(float DeltaTime, float SpeedMultiplier);
	void UpdateShockwaveVisualRing(float Radius, float WallHeight, float RadialThickness, float GlowStrength, const FLinearColor& RingColor);
	void UpdateBeamVisual(const FVector& WorldStart, float YawDeg, float ThicknessScale, float GlowStrength, const FLinearColor& BeamColor, FVector& OutWorldEnd);
	void SetHazardVisualsHidden();
	void SetTopCoreExposed(bool bExposed);
	void ApplyPhaseTransitionPushback();
	void SpawnPhase2Drones(int32 CountToSpawn);
	void CleanupAddsAndHazards();
	void HandleBossDefeated();
	void UpdateDynamicMaterials(float DeltaTime);
	void UpdateArticulatedPose(float DeltaTime);
	void PushBossHUDStatus() const;

	UFUNCTION()
	void HandleSpawnedDroneDestroyed(ASkyDroneEnemy* DestroyedDrone);

	UFUNCTION()
	void HandlePlayerRespawned();

	void TryReplenishDrones();

	// --- Components ---

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UStaticMeshComponent> BasePedestalMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<USceneComponent> RotatingBodyPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UStaticMeshComponent> PelvisThrusterMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UStaticMeshComponent> TorsoArmorMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<USceneComponent> HeadVisorPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UStaticMeshComponent> HeadVisorMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UStaticMeshComponent> VisorOpticMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<USceneComponent> LeftShoulderPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UStaticMeshComponent> LeftPauldronMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UStaticMeshComponent> LeftTurbineCageMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<USceneComponent> LeftForearmPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UStaticMeshComponent> LeftForearmCannonMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<USceneComponent> RightShoulderPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UStaticMeshComponent> RightPauldronMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UStaticMeshComponent> RightTurbineCageMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<USceneComponent> RightForearmPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UStaticMeshComponent> RightForearmCannonMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UStaticMeshComponent> LeftFlankWeakPointMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UStaticMeshComponent> RightFlankWeakPointMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UStaticMeshComponent> TopCoreShieldMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<USceneComponent> TopPetalPivot_0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UStaticMeshComponent> TopPetalMesh_0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<USceneComponent> TopPetalPivot_1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UStaticMeshComponent> TopPetalMesh_1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<USceneComponent> TopPetalPivot_2;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UStaticMeshComponent> TopPetalMesh_2;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<USceneComponent> TopPetalPivot_3;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UStaticMeshComponent> TopPetalMesh_3;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UStaticMeshComponent> TopCoreMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UInstancedStaticMeshComponent> ShockwaveRingMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UStaticMeshComponent> BeamMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Components")
	TObjectPtr<UCombatTargetComponent> CombatTargetComp;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FlankWeakPointMID = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TopCoreMID = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RingEffectMID = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BeamEffectMID = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> VisorOpticMID = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> ThrusterPlumeComp = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> LowHPSmokeComp = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ActiveBeamAudioComp = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ActiveIntroAudioComp = nullptr;

private:
	FTransform InitialWorldTransform = FTransform::Identity;
	float BaseMaxHealth = 1200.0f;
	FVector TopCoreClosedRelLocation = FVector(0.0f, 0.0f, 320.0f);
	FVector TopCoreOpenRelLocation = FVector(0.0f, 0.0f, 365.0f);
	FVector TopShieldClosedRelLocation = FVector(0.0f, 0.0f, 342.0f);
	FVector TopShieldOpenRelLocation = FVector(-95.0f, 0.0f, 290.0f);

	EBossState CurrentState = EBossState::Dormant;
	int32 CurrentPhase = 1;
	bool bTopCoreExposed = false;
	bool bNextAttackIsBeam = false;
	bool bHasPlayedIntro = false;
	bool bIntroArrivalTriggered = false;
	bool bUseIntroGraceCooldown = false;
	float StateElapsed = 0.0f;
	float HitFlashRemaining = 0.0f;
	float AnimClock = 0.0f;
	float PetalOpenAlpha = 0.0f;
	float HitFlinchPitch = 0.0f;
	float HitFlinchYaw = 0.0f;
	float HitShudderRemaining = 0.0f;
	float BeamScorchVFXAccum = 0.0f;
	float ShockwaveWakeVFXAccum = 0.0f;
	float LowHPSparkAccum = 0.0f;
	float DefeatElapsed = 0.0f;
	int32 DefeatExplosionStage = 0;

	FRotator SmoothedLeftShoulderRot = FRotator::ZeroRotator;
	FRotator SmoothedRightShoulderRot = FRotator::ZeroRotator;
	FRotator SmoothedLeftForearmRot = FRotator::ZeroRotator;
	FRotator SmoothedRightForearmRot = FRotator::ZeroRotator;
	FRotator SmoothedTorsoPoseRot = FRotator::ZeroRotator;
	float SmoothedBodyHoverZ = 0.0f;

	// Shockwave state
	float ShockwaveCurrentRadius = 160.0f;
	bool bShockwaveDealtDamage = false;

	// Beam state
	float BeamCenterYaw = 0.0f;
	float BeamStartYaw = 0.0f;
	float BeamSweepSign = 1.0f;
	bool bBeamDealtDamage = false;

	// Phase 2 drones
	TArray<TWeakObjectPtr<ASkyDroneEnemy>> SpawnedDrones;
	FTimerHandle DroneReplenishTimerHandle;
};
