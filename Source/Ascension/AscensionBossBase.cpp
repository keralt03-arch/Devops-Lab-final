// Copyright Epic Games, Inc. All Rights Reserved.

#include "AscensionBossBase.h"
#include "AscensionCharacter.h"
#include "AscensionCloudSubsystem.h"
#include "AscensionHUD.h"
#include "CombatTargetComponent.h"
#include "SkyDroneEnemy.h"
#include "ParkourMovementComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int32 BossShockwaveSegments = 48;
	constexpr float BossInitialShockwaveRadius = 155.0f;

	FAutoConsoleCommand StartBossCommand(
		TEXT("Ascension.StartBoss"),
		TEXT("Starts the first AAscensionBossBase encounter in the current level."),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			if (GEngine == nullptr)
			{
				return;
			}

			for (const FWorldContext& WorldContext : GEngine->GetWorldContexts())
			{
				UWorld* World = WorldContext.World();
				if (World == nullptr || !World->IsGameWorld())
				{
					continue;
				}

				TArray<AActor*> FoundBosses;
				UGameplayStatics::GetAllActorsOfClass(World, AAscensionBossBase::StaticClass(), FoundBosses);
				for (AActor* Actor : FoundBosses)
				{
					if (AAscensionBossBase* Boss = Cast<AAscensionBossBase>(Actor))
					{
						Boss->StartBossEncounter();
					}
				}
			}
		}));
}

AAscensionBossBase::AAscensionBossBase()
{
	PrimaryActorTick.bCanEverTick = true;

	Tags.AddUnique(FName(TEXT("GrapplePoint")));

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	BasePedestalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BasePedestalMesh"));
	BasePedestalMesh->SetupAttachment(SceneRoot);
	BasePedestalMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 45.0f));
	BasePedestalMesh->SetRelativeScale3D(FVector(2.5f, 2.5f, 0.90f));
	BasePedestalMesh->SetCollisionObjectType(ECC_WorldDynamic);
	BasePedestalMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	BasePedestalMesh->SetCollisionResponseToAllChannels(ECR_Block);
	BasePedestalMesh->ComponentTags.AddUnique(FName(TEXT("ArmorPlate")));

	RotatingBodyPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RotatingBodyPivot"));
	RotatingBodyPivot->SetupAttachment(SceneRoot);

	TorsoArmorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TorsoArmorMesh"));
	TorsoArmorMesh->SetupAttachment(RotatingBodyPivot);
	TorsoArmorMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 195.0f));
	TorsoArmorMesh->SetRelativeScale3D(FVector(2.15f, 2.05f, 2.20f));
	TorsoArmorMesh->SetCollisionObjectType(ECC_WorldDynamic);
	TorsoArmorMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	TorsoArmorMesh->SetCollisionResponseToAllChannels(ECR_Block);
	TorsoArmorMesh->ComponentTags.AddUnique(FName(TEXT("ArmorPlate")));

	LeftFlankWeakPointMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftFlankWeakPointMesh"));
	LeftFlankWeakPointMesh->SetupAttachment(RotatingBodyPivot);
	LeftFlankWeakPointMesh->SetRelativeLocation(FVector(24.0f, -142.0f, 215.0f));
	LeftFlankWeakPointMesh->SetRelativeScale3D(FVector(0.88f, 0.88f, 0.88f));
	LeftFlankWeakPointMesh->SetCollisionObjectType(ECC_WorldDynamic);
	LeftFlankWeakPointMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	LeftFlankWeakPointMesh->SetCollisionResponseToAllChannels(ECR_Block);
	LeftFlankWeakPointMesh->SetCastShadow(false);
	LeftFlankWeakPointMesh->SetAffectDynamicIndirectLighting(false);
	LeftFlankWeakPointMesh->SetAffectDistanceFieldLighting(false);
	LeftFlankWeakPointMesh->ComponentTags.AddUnique(FName(TEXT("WeakPoint")));
	LeftFlankWeakPointMesh->ComponentTags.AddUnique(FName(TEXT("GrapplePoint")));

	RightFlankWeakPointMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightFlankWeakPointMesh"));
	RightFlankWeakPointMesh->SetupAttachment(RotatingBodyPivot);
	RightFlankWeakPointMesh->SetRelativeLocation(FVector(24.0f, 142.0f, 215.0f));
	RightFlankWeakPointMesh->SetRelativeScale3D(FVector(0.88f, 0.88f, 0.88f));
	RightFlankWeakPointMesh->SetCollisionObjectType(ECC_WorldDynamic);
	RightFlankWeakPointMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	RightFlankWeakPointMesh->SetCollisionResponseToAllChannels(ECR_Block);
	RightFlankWeakPointMesh->SetCastShadow(false);
	RightFlankWeakPointMesh->SetAffectDynamicIndirectLighting(false);
	RightFlankWeakPointMesh->SetAffectDistanceFieldLighting(false);
	RightFlankWeakPointMesh->ComponentTags.AddUnique(FName(TEXT("WeakPoint")));
	RightFlankWeakPointMesh->ComponentTags.AddUnique(FName(TEXT("GrapplePoint")));

	TopCoreShieldMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TopCoreShieldMesh"));
	TopCoreShieldMesh->SetupAttachment(RotatingBodyPivot);
	TopCoreShieldMesh->SetRelativeLocation(TopShieldClosedRelLocation);
	TopCoreShieldMesh->SetRelativeScale3D(FVector(1.55f, 1.55f, 0.72f));
	TopCoreShieldMesh->SetCollisionObjectType(ECC_WorldDynamic);
	TopCoreShieldMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	TopCoreShieldMesh->SetCollisionResponseToAllChannels(ECR_Block);
	TopCoreShieldMesh->ComponentTags.AddUnique(FName(TEXT("ArmorPlate")));

	TopCoreMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TopCoreMesh"));
	TopCoreMesh->SetupAttachment(RotatingBodyPivot);
	TopCoreMesh->SetRelativeLocation(TopCoreClosedRelLocation);
	TopCoreMesh->SetRelativeScale3D(FVector(1.05f, 1.05f, 1.05f));
	TopCoreMesh->SetCollisionObjectType(ECC_WorldDynamic);
	TopCoreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TopCoreMesh->SetCollisionResponseToAllChannels(ECR_Block);
	TopCoreMesh->SetCastShadow(false);
	TopCoreMesh->SetAffectDynamicIndirectLighting(false);
	TopCoreMesh->SetAffectDistanceFieldLighting(false);
	TopCoreMesh->SetVisibility(false);
	TopCoreMesh->ComponentTags.AddUnique(FName(TEXT("WeakPoint")));
	TopCoreMesh->ComponentTags.AddUnique(FName(TEXT("HighWeakPoint")));
	TopCoreMesh->ComponentTags.AddUnique(FName(TEXT("GrapplePoint")));

	ShockwaveRingMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ShockwaveRingMesh"));
	ShockwaveRingMesh->SetupAttachment(SceneRoot);
	ShockwaveRingMesh->SetUsingAbsoluteLocation(true);
	ShockwaveRingMesh->SetUsingAbsoluteRotation(true);
	ShockwaveRingMesh->SetUsingAbsoluteScale(true);
	ShockwaveRingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShockwaveRingMesh->SetCastShadow(false);
	ShockwaveRingMesh->SetAffectDynamicIndirectLighting(false);
	ShockwaveRingMesh->SetAffectDistanceFieldLighting(false);
	ShockwaveRingMesh->SetBoundsScale(12.0f);
	ShockwaveRingMesh->SetVisibility(false);

	BeamMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeamMesh"));
	BeamMesh->SetupAttachment(SceneRoot);
	BeamMesh->SetUsingAbsoluteLocation(true);
	BeamMesh->SetUsingAbsoluteRotation(true);
	BeamMesh->SetUsingAbsoluteScale(true);
	BeamMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BeamMesh->SetCastShadow(false);
	BeamMesh->SetAffectDynamicIndirectLighting(false);
	BeamMesh->SetAffectDistanceFieldLighting(false);
	BeamMesh->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMeshFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMeshFinder.Succeeded())
	{
		TorsoArmorMesh->SetStaticMesh(CubeMeshFinder.Object);
		ShockwaveRingMesh->SetStaticMesh(CubeMeshFinder.Object);
		BeamMesh->SetStaticMesh(CubeMeshFinder.Object);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMeshFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMeshFinder.Succeeded())
	{
		BasePedestalMesh->SetStaticMesh(CylinderMeshFinder.Object);
		TopCoreShieldMesh->SetStaticMesh(CylinderMeshFinder.Object);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMeshFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMeshFinder.Succeeded())
	{
		LeftFlankWeakPointMesh->SetStaticMesh(SphereMeshFinder.Object);
		RightFlankWeakPointMesh->SetStaticMesh(SphereMeshFinder.Object);
		TopCoreMesh->SetStaticMesh(SphereMeshFinder.Object);
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> EmissiveMatFinder(TEXT("/Game/FirstPerson/Materials/M_DroneEmissive.M_DroneEmissive"));
	if (EmissiveMatFinder.Succeeded())
	{
		WeakPointBaseMaterial = EmissiveMatFinder.Object;
		HazardEffectBaseMaterial = EmissiveMatFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ArmorMatFinder(TEXT("/Game/FirstPerson/Materials/MI_DroneChassis.MI_DroneChassis"));
	if (ArmorMatFinder.Succeeded())
	{
		ArmorPlateMaterial = ArmorMatFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> ShockwaveSfxFinder(TEXT("/Engine/VREditor/Sounds/VR_teleport_Cue.VR_teleport_Cue"));
	if (ShockwaveSfxFinder.Succeeded())
	{
		ShockwaveSFX = ShockwaveSfxFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> BeamFireSfxFinder(TEXT("/Engine/VREditor/Sounds/UI/Laser_Pull.Laser_Pull"));
	if (BeamFireSfxFinder.Succeeded())
	{
		BeamFireSFX = BeamFireSfxFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> BeamHumSfxFinder(TEXT("/Engine/VREditor/Sounds/VR_WorldMoveLoop_01_Cue.VR_WorldMoveLoop_01_Cue"));
	if (BeamHumSfxFinder.Succeeded())
	{
		BeamHumSFX = BeamHumSfxFinder.Object;
		IntroRiseSFX = BeamHumSfxFinder.Object;
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> PhaseDefeatSfxFinder(TEXT("/Game/Weapons/GrenadeLauncher/Audio/FirstPersonTemplateWeaponFire02.FirstPersonTemplateWeaponFire02"));
	if (PhaseDefeatSfxFinder.Succeeded())
	{
		PhaseShiftSFX = PhaseDefeatSfxFinder.Object;
		DefeatSFX = PhaseDefeatSfxFinder.Object;
		IntroArrivalSFX = PhaseDefeatSfxFinder.Object;
	}

	CombatTargetComp = CreateDefaultSubobject<UCombatTargetComponent>(TEXT("CombatTarget"));
	CombatTargetComp->bCanBeGrappled = true;
	CombatTargetComp->bGrantsMeleeBounce = true;
	CombatTargetComp->GrappleAttachComponent = nullptr;
	CombatTargetComp->WeakPointCoreComponent = nullptr;
	CombatTargetComp->WeakPointTag = FName(TEXT("WeakPoint"));
	CombatTargetComp->WeakPointDamageMultiplier = 2.0f;
	CombatTargetComp->HighValueWeakPointTag = FName(TEXT("HighWeakPoint"));
	CombatTargetComp->HighValueWeakPointDamageMultiplier = 2.5f;
	CombatTargetComp->ArmorPlateTag = FName(TEXT("ArmorPlate"));
	CombatTargetComp->ArmorDamageMultiplier = 0.1f;

	Phase2DroneOffsets = {
		FVector(460.0f, -520.0f, 430.0f),
		FVector(460.0f, 520.0f, 430.0f),
		FVector(-140.0f, 620.0f, 460.0f)
	};
}

void AAscensionBossBase::BeginPlay()
{
	Super::BeginPlay();

	Tags.AddUnique(FName(TEXT("GrapplePoint")));
	InitialWorldTransform = GetActorTransform();
	BaseMaxHealth = FMath::Max(100.0f, MaxHealth);

	if (ArmorPlateMaterial != nullptr)
	{
		if (BasePedestalMesh != nullptr)
		{
			BasePedestalMesh->SetMaterial(0, ArmorPlateMaterial.Get());
		}
		if (TorsoArmorMesh != nullptr)
		{
			TorsoArmorMesh->SetMaterial(0, ArmorPlateMaterial.Get());
		}
		if (TopCoreShieldMesh != nullptr)
		{
			TopCoreShieldMesh->SetMaterial(0, ArmorPlateMaterial.Get());
		}
	}

	auto SetupNonIndirectEmissiveComp = [](UPrimitiveComponent* Comp)
	{
		if (Comp != nullptr)
		{
			Comp->SetCastShadow(false);
			Comp->SetAffectDynamicIndirectLighting(false);
			Comp->SetAffectDistanceFieldLighting(false);
		}
	};

	SetupNonIndirectEmissiveComp(LeftFlankWeakPointMesh.Get());
	SetupNonIndirectEmissiveComp(RightFlankWeakPointMesh.Get());
	SetupNonIndirectEmissiveComp(TopCoreMesh.Get());
	SetupNonIndirectEmissiveComp(ShockwaveRingMesh.Get());
	SetupNonIndirectEmissiveComp(BeamMesh.Get());

	if (WeakPointBaseMaterial != nullptr)
	{
		if (LeftFlankWeakPointMesh != nullptr)
		{
			FlankWeakPointMID = LeftFlankWeakPointMesh->CreateDynamicMaterialInstance(0, WeakPointBaseMaterial.Get());
			if (RightFlankWeakPointMesh != nullptr && FlankWeakPointMID != nullptr)
			{
				RightFlankWeakPointMesh->SetMaterial(0, FlankWeakPointMID.Get());
			}
		}
		if (TopCoreMesh != nullptr)
		{
			TopCoreMID = TopCoreMesh->CreateDynamicMaterialInstance(0, WeakPointBaseMaterial.Get());
		}
	}

	if (HazardEffectBaseMaterial != nullptr)
	{
		if (ShockwaveRingMesh != nullptr)
		{
			RingEffectMID = ShockwaveRingMesh->CreateDynamicMaterialInstance(0, HazardEffectBaseMaterial.Get());
		}
		if (BeamMesh != nullptr)
		{
			BeamEffectMID = BeamMesh->CreateDynamicMaterialInstance(0, HazardEffectBaseMaterial.Get());
		}
	}

	if (ShockwaveRingMesh != nullptr && ShockwaveRingMesh->GetInstanceCount() == 0)
	{
		for (int32 SegmentIndex = 0; SegmentIndex < BossShockwaveSegments; ++SegmentIndex)
		{
			ShockwaveRingMesh->AddInstance(FTransform::Identity, true);
		}
	}

	if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		PlayerChar->OnPlayerRespawned.AddUniqueDynamic(this, &AAscensionBossBase::HandlePlayerRespawned);
	}

	ResetBoss();

	if (!bStartDormant)
	{
		StartBossEncounter();
	}
}

void AAscensionBossBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DroneReplenishTimerHandle);
	}
	if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		PlayerChar->OnPlayerRespawned.RemoveDynamic(this, &AAscensionBossBase::HandlePlayerRespawned);
	}
	CleanupAddsAndHazards();
	Super::EndPlay(EndPlayReason);
}

void AAscensionBossBase::StartBossEncounter()
{
	if (IsEncounterActive() || IsDefeated())
	{
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DroneReplenishTimerHandle);
	}

	if (UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this))
	{
		MaxHealth = FMath::Max(100.0f, BaseMaxHealth * Cloud->GetLiveTuning().BossHealthMultiplier);
		Cloud->NotifyBossEncounterStarted();
	}

	CurrentHealth = MaxHealth;
	CurrentPhase = 1;
	bTopCoreExposed = false;
	bNextAttackIsBeam = false;
	bShockwaveDealtDamage = false;
	bBeamDealtDamage = false;
	SetTopCoreExposed(false);

	if (!bHasPlayedIntro)
	{
		bHasPlayedIntro = true;
		bUseIntroGraceCooldown = true;
		EnterState(EBossState::IntroReveal);
		OnBossEncounterStarted.Broadcast();
		return;
	}

	if (RotatingBodyPivot != nullptr)
	{
		RotatingBodyPivot->SetRelativeLocation(FVector::ZeroVector);
		RotatingBodyPivot->SetVisibility(true, true);
	}
	if (CombatTargetComp != nullptr)
	{
		CombatTargetComp->bCanBeGrappled = true;
	}
	if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		PlayerChar->SetBossCinematicState(false, nullptr);
	}
	if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
		{
			HUD->SetCinematicRevealMode(false);
			HUD->SetDemoComplete(false);
			HUD->SetTrackedBoss(this, BossDisplayName, Phase2HealthFraction);
		}
	}

	bUseIntroGraceCooldown = true;
	EnterState(EBossState::IdleRecover);
	PushBossHUDStatus();
	OnBossEncounterStarted.Broadcast();
}

void AAscensionBossBase::ResetBossForFullReplay()
{
	bHasPlayedIntro = false;
	ResetBoss();
}

void AAscensionBossBase::SkipIntroReveal()
{
	if (CurrentState == EBossState::IntroReveal && StateElapsed >= IntroMinSkipTime)
	{
		FinishIntroReveal();
	}
}

void AAscensionBossBase::FinishIntroReveal()
{
	if (CurrentState != EBossState::IntroReveal)
	{
		return;
	}

	if (ActiveIntroAudioComp != nullptr)
	{
		ActiveIntroAudioComp->Stop();
		ActiveIntroAudioComp = nullptr;
	}

	SetHazardVisualsHidden();

	if (RotatingBodyPivot != nullptr)
	{
		RotatingBodyPivot->SetRelativeLocation(FVector::ZeroVector);
		RotatingBodyPivot->SetVisibility(true, true);
	}

	if (CombatTargetComp != nullptr)
	{
		CombatTargetComp->bCanBeGrappled = true;
	}

	if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		PlayerChar->SetBossCinematicState(false, nullptr);
	}

	if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
		{
			HUD->SetCinematicRevealMode(false);
			HUD->SetDemoComplete(false);
			HUD->SetTrackedBoss(this, BossDisplayName, Phase2HealthFraction);
		}
	}

	bUseIntroGraceCooldown = true;
	EnterState(EBossState::IdleRecover);
	PushBossHUDStatus();
}

void AAscensionBossBase::ResetBoss()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DroneReplenishTimerHandle);
	}

	CleanupAddsAndHazards();
	SetActorTransform(InitialWorldTransform, false, nullptr, ETeleportType::TeleportPhysics);

	if (RotatingBodyPivot != nullptr)
	{
		RotatingBodyPivot->SetRelativeRotation(FRotator::ZeroRotator);
		const bool bKeepSubmerged = !bHasPlayedIntro && bStartDormant;
		RotatingBodyPivot->SetRelativeLocation(bKeepSubmerged ? FVector(0.0f, 0.0f, -IntroSubmergeDepth) : FVector::ZeroVector);
		RotatingBodyPivot->SetVisibility(!bKeepSubmerged, true);
	}

	CurrentState = EBossState::Dormant;
	CurrentPhase = 1;
	if (const UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this))
	{
		MaxHealth = FMath::Max(100.0f, BaseMaxHealth * Cloud->GetLiveTuning().BossHealthMultiplier);
	}
	CurrentHealth = MaxHealth;
	StateElapsed = 0.0f;
	HitFlashRemaining = 0.0f;
	bNextAttackIsBeam = false;
	bShockwaveDealtDamage = false;
	bBeamDealtDamage = false;
	bIntroArrivalTriggered = false;
	bUseIntroGraceCooldown = false;
	ShockwaveCurrentRadius = BossInitialShockwaveRadius;

	Tags.Remove(FName(TEXT("Dead")));
	Tags.AddUnique(FName(TEXT("GrapplePoint")));

	if (CombatTargetComp != nullptr)
	{
		CombatTargetComp->MarkDead(false);
		CombatTargetComp->bCanBeGrappled = false;
	}

	SetActorEnableCollision(true);
	SetActorHiddenInGame(false);
	SetActorTickEnabled(true);
	SetTopCoreExposed(false);
	UpdateDynamicMaterials(0.0f);

	if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		PlayerChar->SetBossCinematicState(false, nullptr);
	}

	if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
		{
			HUD->SetCinematicRevealMode(false);
			HUD->ClearTrackedBoss();
			HUD->SetDemoComplete(false);
		}
	}
}

void AAscensionBossBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UpdateDynamicMaterials(DeltaTime);

	if (CurrentState == EBossState::Dormant || CurrentState == EBossState::Defeated)
	{
		return;
	}

	StateElapsed += DeltaTime;
	const UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this);
	const float CloudCadence = Cloud != nullptr ? Cloud->GetLiveTuning().BossCadenceMultiplier : 1.0f;
	const float CadenceScale = ((CurrentPhase >= 2) ? FMath::Max(1.0f, Phase2CadenceMultiplier) : 1.0f) * CloudCadence;
	AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));

	switch (CurrentState)
	{
	case EBossState::IntroReveal:
	{
		const float RevealDuration = FMath::Max(0.8f, IntroRevealDuration);
		const float Alpha = FMath::Clamp(StateElapsed / RevealDuration, 0.0f, 1.0f);
		const float RiseAlpha = FMath::Clamp(Alpha / 0.78f, 0.0f, 1.0f);
		const float EasedZ = FMath::InterpEaseInOut(-IntroSubmergeDepth, 0.0f, RiseAlpha, 2.2f);

		if (RotatingBodyPivot != nullptr)
		{
			RotatingBodyPivot->SetRelativeLocation(FVector(0.0f, 0.0f, EasedZ));
			UpdateYawTracking(DeltaTime, 0.65f);
		}

		if (RiseAlpha < 1.0f && PlayerChar != nullptr)
		{
			PlayerChar->TriggerCameraShake(0.42f, 0.16f);
		}

		if (!bIntroArrivalTriggered && Alpha >= 0.78f)
		{
			bIntroArrivalTriggered = true;
			if (ActiveIntroAudioComp != nullptr)
			{
				ActiveIntroAudioComp->Stop();
				ActiveIntroAudioComp = nullptr;
			}
			if (IntroArrivalSFX != nullptr && GetWorld() != nullptr)
			{
				UGameplayStatics::PlaySoundAtLocation(this, IntroArrivalSFX.Get(), GetActorLocation(), 1.15f, 0.62f);
			}
			if (PlayerChar != nullptr)
			{
				PlayerChar->TriggerCameraShake(1.9f, 0.45f);
				PlayerChar->TriggerFOVImpulse(5.5f);
			}
		}

		if (Alpha >= 0.78f)
		{
			const float PulseAlpha = FMath::Clamp((Alpha - 0.78f) / 0.22f, 0.0f, 1.0f);
			const float PulseRadius = FMath::Lerp(160.0f, 780.0f, PulseAlpha);
			UpdateShockwaveVisualRing(
				PulseRadius,
				42.0f * (1.0f - PulseAlpha * 0.45f),
				54.0f,
				2.3f * (1.0f - PulseAlpha * 0.65f),
				FLinearColor(1.0f, 0.42f, 0.10f, 1.0f));
		}

		if (StateElapsed >= RevealDuration)
		{
			FinishIntroReveal();
		}
		break;
	}

	case EBossState::IdleRecover:
	{
		UpdateYawTracking(DeltaTime, 1.0f);
		const float RecoverTime = bUseIntroGraceCooldown
			? FMath::Max(0.4f, IntroPostRevealGraceDuration)
			: FMath::Max(0.25f, IdleRecoverDuration / CadenceScale);
		if (StateElapsed >= RecoverTime)
		{
			bUseIntroGraceCooldown = false;
			const EBossState NextTelegraph = bNextAttackIsBeam ? EBossState::TelegraphBeam : EBossState::TelegraphShockwave;
			bNextAttackIsBeam = !bNextAttackIsBeam;
			EnterState(NextTelegraph);
		}
		break;
	}

	case EBossState::TelegraphShockwave:
	{
		UpdateYawTracking(DeltaTime, 0.75f);
		const float Duration = FMath::Max(0.25f, TelegraphShockwaveDuration / FMath::Lerp(1.0f, CadenceScale, 0.5f));
		const float Alpha = FMath::Clamp(StateElapsed / Duration, 0.0f, 1.0f);
		const float Pulse = 0.5f + 0.5f * FMath::Sin(Alpha * PI * 6.0f);
		const float Radius = FMath::Lerp(160.0f, 220.0f, Alpha);
		UpdateShockwaveVisualRing(Radius, 18.0f, 22.0f, 1.4f + Pulse * 1.1f, FLinearColor(1.0f, 0.55f, 0.08f, 1.0f));
		if (StateElapsed >= Duration)
		{
			EnterState(EBossState::ShockwaveActive);
		}
		break;
	}

	case EBossState::ShockwaveActive:
	{
		const float ExpandRate = ShockwaveExpandSpeed * CadenceScale;
		ShockwaveCurrentRadius += ExpandRate * DeltaTime;
		UpdateShockwaveVisualRing(
			ShockwaveCurrentRadius,
			ShockwaveDamageHeight * 0.92f,
			ShockwaveRingHalfThickness * 1.4f,
			2.2f,
			FLinearColor(1.0f, 0.30f, 0.06f, 1.0f));

		if (!bShockwaveDealtDamage && PlayerChar != nullptr && !PlayerChar->IsDead())
		{
			const FVector BossLoc = GetActorLocation();
			const FVector PlayerLoc = PlayerChar->GetActorLocation();
			const float PlayerDist2D = FVector::Dist2D(BossLoc, PlayerLoc);
			const UCapsuleComponent* Capsule = PlayerChar->GetCapsuleComponent();
			const float PlayerRadius = Capsule != nullptr ? Capsule->GetScaledCapsuleRadius() : 34.0f;
			const float PlayerHalfHeight = Capsule != nullptr ? Capsule->GetScaledCapsuleHalfHeight() : 96.0f;
			const float PlayerFeetZ = PlayerLoc.Z - PlayerHalfHeight;

			const float InnerRadius = FMath::Max(0.0f, ShockwaveCurrentRadius - ShockwaveRingHalfThickness - PlayerRadius * 0.65f);
			const float OuterRadius = ShockwaveCurrentRadius + ShockwaveRingHalfThickness + PlayerRadius * 0.65f;
			if (PlayerDist2D >= InnerRadius && PlayerDist2D <= OuterRadius && PlayerFeetZ < (BossLoc.Z + ShockwaveDamageHeight))
			{
				bShockwaveDealtDamage = true;
				UGameplayStatics::ApplyDamage(PlayerChar, ShockwaveDamage, nullptr, this, UDamageType::StaticClass());
			}
		}

		if (ShockwaveCurrentRadius >= ShockwaveMaxRadius)
		{
			EnterState(EBossState::IdleRecover);
		}
		break;
	}

	case EBossState::TelegraphBeam:
	{
		const float Duration = FMath::Max(0.25f, TelegraphBeamDuration / FMath::Lerp(1.0f, CadenceScale, 0.5f));
		const float Alpha = FMath::Clamp(StateElapsed / Duration, 0.0f, 1.0f);
		const FVector BossLoc = GetActorLocation();
		const FVector BeamOrigin(BossLoc.X, BossLoc.Y, BossLoc.Z + BeamHeightAboveFloor);

		float SightYaw = BeamCenterYaw;
		if (Alpha < 0.60f && PlayerChar != nullptr)
		{
			UpdateYawTracking(DeltaTime, 0.70f);
			const FVector ToPlayer = PlayerChar->GetActorLocation() - BossLoc;
			if (!ToPlayer.IsNearlyZero())
			{
				BeamCenterYaw = ToPlayer.Rotation().Yaw;
				const float CurrentBodyYaw = RotatingBodyPivot != nullptr ? RotatingBodyPivot->GetComponentRotation().Yaw : BeamCenterYaw;
				const float DeltaYaw = FRotator::NormalizeAxis(BeamCenterYaw - CurrentBodyYaw);
				BeamSweepSign = (DeltaYaw >= 0.0f) ? 1.0f : -1.0f;
			}
			SightYaw = BeamCenterYaw;
		}
		else
		{
			const float WindupAlpha = FMath::Clamp((Alpha - 0.60f) / 0.40f, 0.0f, 1.0f);
			BeamStartYaw = BeamCenterYaw - BeamSweepSign * (BeamSweepArcDeg * 0.5f);
			SightYaw = BeamCenterYaw + FRotator::NormalizeAxis(BeamStartYaw - BeamCenterYaw) * WindupAlpha;
		}

		const float Pulse = 0.5f + 0.5f * FMath::Sin(Alpha * PI * 8.0f);
		FVector UnusedEnd;
		UpdateBeamVisual(BeamOrigin, SightYaw, 0.06f, 1.5f + Pulse * 0.9f, FLinearColor(1.0f, 0.45f, 0.12f, 1.0f), UnusedEnd);

		if (StateElapsed >= Duration)
		{
			EnterState(EBossState::BeamSweepActive);
		}
		break;
	}

	case EBossState::BeamSweepActive:
	{
		const float Duration = FMath::Max(0.30f, BeamSweepDuration / CadenceScale);
		const float Alpha = FMath::Clamp(StateElapsed / Duration, 0.0f, 1.0f);
		const float CurrentBeamYaw = BeamStartYaw + BeamSweepSign * (BeamSweepArcDeg * Alpha);
		const FVector BossLoc = GetActorLocation();
		const FVector BeamOrigin(BossLoc.X, BossLoc.Y, BossLoc.Z + BeamHeightAboveFloor);

		if (RotatingBodyPivot != nullptr)
		{
			FRotator BodyRot = RotatingBodyPivot->GetComponentRotation();
			BodyRot.Yaw = CurrentBeamYaw;
			RotatingBodyPivot->SetWorldRotation(BodyRot);
		}

		FVector BeamEnd = BeamOrigin;
		UpdateBeamVisual(BeamOrigin, CurrentBeamYaw, 0.30f, 2.3f, FLinearColor(1.0f, 0.16f, 0.10f, 1.0f), BeamEnd);

		if (!bBeamDealtDamage && PlayerChar != nullptr && !PlayerChar->IsDead())
		{
			const UCapsuleComponent* Capsule = PlayerChar->GetCapsuleComponent();
			const float PlayerHalfHeight = Capsule != nullptr ? Capsule->GetScaledCapsuleHalfHeight() : 96.0f;
			const float PlayerRadius = Capsule != nullptr ? Capsule->GetScaledCapsuleRadius() : 34.0f;
			const FVector PlayerLoc = PlayerChar->GetActorLocation();
			const float PlayerMinZ = PlayerLoc.Z - PlayerHalfHeight;
			const float PlayerMaxZ = PlayerLoc.Z + PlayerHalfHeight;
			const float BeamMinZ = BeamOrigin.Z - BeamHitHalfRadius;
			const float BeamMaxZ = BeamOrigin.Z + BeamHitHalfRadius;

			// Sliding drops PlayerMaxZ to ~112 cm above arena floor while BeamMinZ sits at ~122 cm, dodging cleanly underneath.
			if (PlayerMaxZ >= BeamMinZ && PlayerMinZ <= BeamMaxZ)
			{
				const FVector Start2D(BeamOrigin.X, BeamOrigin.Y, 0.0f);
				const FVector End2D(BeamEnd.X, BeamEnd.Y, 0.0f);
				const FVector Player2D(PlayerLoc.X, PlayerLoc.Y, 0.0f);
				const float DistSq2D = FMath::PointDistToSegmentSquared(Player2D, Start2D, End2D);
				if (DistSq2D <= FMath::Square(BeamHitHalfRadius + PlayerRadius * 0.70f))
				{
					bBeamDealtDamage = true;
					UGameplayStatics::ApplyDamage(PlayerChar, BeamDamage, nullptr, this, UDamageType::StaticClass());
				}
			}
		}

		if (StateElapsed >= Duration)
		{
			EnterState(EBossState::IdleRecover);
		}
		break;
	}

	case EBossState::PhaseTransition:
	{
		if (StateElapsed >= PhaseTransitionDuration)
		{
			EnterState(EBossState::IdleRecover);
		}
		break;
	}

	default:
		break;
	}
}

void AAscensionBossBase::EnterState(EBossState NewState)
{
	CurrentState = NewState;
	StateElapsed = 0.0f;
	SetHazardVisualsHidden();

	switch (NewState)
	{
	case EBossState::IntroReveal:
		bIntroArrivalTriggered = false;
		bShockwaveDealtDamage = false;
		bBeamDealtDamage = false;
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(DroneReplenishTimerHandle);
		}
		if (CombatTargetComp != nullptr)
		{
			CombatTargetComp->bCanBeGrappled = false;
		}
		if (RotatingBodyPivot != nullptr)
		{
			RotatingBodyPivot->SetRelativeLocation(FVector(0.0f, 0.0f, -IntroSubmergeDepth));
			RotatingBodyPivot->SetVisibility(true, true);
		}
		if (IntroRiseSFX != nullptr && RotatingBodyPivot != nullptr)
		{
			ActiveIntroAudioComp = UGameplayStatics::SpawnSoundAttached(IntroRiseSFX.Get(), RotatingBodyPivot.Get());
			if (ActiveIntroAudioComp != nullptr)
			{
				ActiveIntroAudioComp->SetPitchMultiplier(0.62f);
				ActiveIntroAudioComp->SetVolumeMultiplier(0.85f);
			}
		}
		if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
		{
			PlayerChar->SetBossCinematicState(true, this);
		}
		if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
		{
			if (AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
			{
				HUD->ClearTrackedBoss();
				HUD->SetDemoComplete(false);
				HUD->SetCinematicRevealMode(true, BossDisplayName, BossSubtitleText);
			}
		}
		break;

	case EBossState::TelegraphShockwave:
		bShockwaveDealtDamage = false;
		ShockwaveCurrentRadius = BossInitialShockwaveRadius;
		PushBossHUDStatus();
		break;

	case EBossState::ShockwaveActive:
		bShockwaveDealtDamage = false;
		ShockwaveCurrentRadius = BossInitialShockwaveRadius;
		if (ShockwaveSFX != nullptr && GetWorld() != nullptr)
		{
			UGameplayStatics::PlaySoundAtLocation(this, ShockwaveSFX.Get(), GetActorLocation(), 1.0f, 0.72f);
		}
		if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
		{
			PlayerChar->TriggerCameraShake(1.6f, 0.35f);
		}
		break;

	case EBossState::TelegraphBeam:
		bBeamDealtDamage = false;
		BeamSweepSign = FMath::RandBool() ? 1.0f : -1.0f;
		if (const AActor* PlayerChar = UGameplayStatics::GetPlayerCharacter(this, 0))
		{
			const FVector Delta = PlayerChar->GetActorLocation() - GetActorLocation();
			if (!Delta.IsNearlyZero())
			{
				BeamCenterYaw = Delta.Rotation().Yaw;
			}
		}
		PushBossHUDStatus();
		break;

	case EBossState::BeamSweepActive:
		bBeamDealtDamage = false;
		BeamStartYaw = BeamCenterYaw - BeamSweepSign * (BeamSweepArcDeg * 0.5f);
		if (BeamFireSFX != nullptr && GetWorld() != nullptr)
		{
			UGameplayStatics::PlaySoundAtLocation(this, BeamFireSFX.Get(), GetActorLocation(), 0.9f, 0.85f);
		}
		if (BeamHumSFX != nullptr && BeamMesh != nullptr)
		{
			ActiveBeamAudioComp = UGameplayStatics::SpawnSoundAttached(BeamHumSFX.Get(), BeamMesh.Get());
			if (ActiveBeamAudioComp != nullptr)
			{
				ActiveBeamAudioComp->SetPitchMultiplier(0.92f);
			}
		}
		break;

	case EBossState::PhaseTransition:
		CurrentPhase = 2;
		SetTopCoreExposed(true);
		ApplyPhaseTransitionPushback();
		SpawnPhase2Drones(FMath::Max(1, Phase2DroneOffsets.Num()));
		if (PhaseShiftSFX != nullptr && GetWorld() != nullptr)
		{
			UGameplayStatics::PlaySoundAtLocation(this, PhaseShiftSFX.Get(), GetActorLocation(), 1.15f, 0.56f);
		}
		if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
		{
			PlayerChar->TriggerCameraShake(2.2f, 0.45f);
			PlayerChar->TriggerFOVImpulse(6.0f);
		}
		if (PhaseShiftVFX != nullptr && GetWorld() != nullptr)
		{
			if (UNiagaraComponent* VFX = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				GetWorld(), PhaseShiftVFX.Get(), GetActorLocation() + FVector(0.0f, 0.0f, 240.0f)))
			{
				VFX->SetAffectDynamicIndirectLighting(false);
			}
		}
		OnBossPhaseChanged.Broadcast(2);
		if (UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this))
		{
			Cloud->NotifyBossPhaseChanged(2, CurrentHealth);
		}
		PushBossHUDStatus();
		break;

	case EBossState::IdleRecover:
		if (CombatTargetComp != nullptr)
		{
			CombatTargetComp->bCanBeGrappled = true;
		}
		PushBossHUDStatus();
		break;

	default:
		break;
	}
}

float AAscensionBossBase::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (IsInvulnerable() || DamageAmount <= 0.0f)
	{
		return 0.0f;
	}

	const float AppliedDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (AppliedDamage <= 0.0f)
	{
		return 0.0f;
	}

	CurrentHealth = FMath::Clamp(CurrentHealth - AppliedDamage, 0.0f, MaxHealth);
	HitFlashRemaining = HitFlashDuration;
	UpdateDynamicMaterials(0.0f);

	if (CurrentHealth <= 0.0f)
	{
		HandleBossDefeated();
		return AppliedDamage;
	}

	if (CurrentPhase == 1 && CurrentHealth <= (MaxHealth * Phase2HealthFraction))
	{
		EnterState(EBossState::PhaseTransition);
	}
	else
	{
		PushBossHUDStatus();
	}

	return AppliedDamage;
}

void AAscensionBossBase::UpdateYawTracking(float DeltaTime, float SpeedMultiplier)
{
	if (RotatingBodyPivot == nullptr)
	{
		return;
	}

	const AActor* PlayerChar = UGameplayStatics::GetPlayerCharacter(this, 0);
	if (PlayerChar == nullptr)
	{
		return;
	}

	const FVector ToPlayer = PlayerChar->GetActorLocation() - GetActorLocation();
	if (ToPlayer.SizeSquared2D() <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	FRotator CurrentRot = RotatingBodyPivot->GetComponentRotation();
	const FRotator DesiredRot(0.0f, ToPlayer.Rotation().Yaw, 0.0f);
	const float TrackSpeed = FMath::Max(0.0f, YawTrackSpeedDegPerSec * SpeedMultiplier);
	RotatingBodyPivot->SetWorldRotation(FMath::RInterpConstantTo(CurrentRot, DesiredRot, DeltaTime, TrackSpeed));
}

void AAscensionBossBase::UpdateShockwaveVisualRing(
	float Radius,
	float WallHeight,
	float RadialThickness,
	float GlowStrength,
	const FLinearColor& RingColor)
{
	if (ShockwaveRingMesh == nullptr || ShockwaveRingMesh->GetInstanceCount() <= 0)
	{
		return;
	}

	if (RingEffectMID != nullptr)
	{
		RingEffectMID->SetVectorParameterValue(TEXT("EmissiveColor"), RingColor);
		RingEffectMID->SetScalarParameterValue(TEXT("GlowIntensity"), GlowStrength);
		RingEffectMID->SetScalarParameterValue(TEXT("HitFlash"), 0.0f);
	}

	const int32 SegmentCount = ShockwaveRingMesh->GetInstanceCount();
	const FVector Center = GetActorLocation();
	const float SegmentArcLen = (2.0f * PI * Radius / static_cast<float>(SegmentCount)) * 1.06f;

	for (int32 Index = 0; Index < SegmentCount; ++Index)
	{
		const float AngleRad = (2.0f * PI * static_cast<float>(Index)) / static_cast<float>(SegmentCount);
		const FVector RadialDir(FMath::Cos(AngleRad), FMath::Sin(AngleRad), 0.0f);
		const FVector SegPos = Center + RadialDir * Radius + FVector(0.0f, 0.0f, WallHeight * 0.5f);
		const FRotator SegRot(0.0f, FMath::RadiansToDegrees(AngleRad), 0.0f);
		const FVector SegScale(
			FMath::Max(0.05f, RadialThickness / 100.0f),
			FMath::Max(0.05f, SegmentArcLen / 100.0f),
			FMath::Max(0.05f, WallHeight / 100.0f));
		ShockwaveRingMesh->UpdateInstanceTransform(Index, FTransform(SegRot, SegPos, SegScale), true, Index == (SegmentCount - 1), true);
	}

	ShockwaveRingMesh->SetVisibility(true);
}

void AAscensionBossBase::UpdateBeamVisual(
	const FVector& WorldStart,
	float YawDeg,
	float ThicknessScale,
	float GlowStrength,
	const FLinearColor& BeamColor,
	FVector& OutWorldEnd)
{
	const FVector Dir = FRotator(0.0f, YawDeg, 0.0f).Vector().GetSafeNormal2D();
	const FVector TraceStart = WorldStart + Dir * 115.0f;
	const FVector TraceEnd = WorldStart + Dir * BeamMaxRange;
	OutWorldEnd = TraceEnd;

	if (UWorld* World = GetWorld())
	{
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(BossBeamCoverTrace), false, this);
		if (const AActor* PlayerChar = UGameplayStatics::GetPlayerCharacter(this, 0))
		{
			QueryParams.AddIgnoredActor(PlayerChar);
		}
		for (const TWeakObjectPtr<ASkyDroneEnemy>& DronePtr : SpawnedDrones)
		{
			if (const ASkyDroneEnemy* Drone = DronePtr.Get())
			{
				QueryParams.AddIgnoredActor(Drone);
			}
		}

		FHitResult CoverHit;
		if (World->LineTraceSingleByChannel(CoverHit, TraceStart, TraceEnd, ECC_Visibility, QueryParams) && CoverHit.bBlockingHit)
		{
			OutWorldEnd = CoverHit.ImpactPoint;
		}
	}

	if (BeamMesh != nullptr)
	{
		if (BeamEffectMID != nullptr)
		{
			BeamEffectMID->SetVectorParameterValue(TEXT("EmissiveColor"), BeamColor);
			BeamEffectMID->SetScalarParameterValue(TEXT("GlowIntensity"), GlowStrength);
			BeamEffectMID->SetScalarParameterValue(TEXT("HitFlash"), 0.0f);
		}

		const FVector Span = OutWorldEnd - TraceStart;
		const float Length = FMath::Max(20.0f, Span.Size());
		const FVector MidPoint = (TraceStart + OutWorldEnd) * 0.5f;
		BeamMesh->SetWorldLocationAndRotation(MidPoint, Dir.Rotation());
		BeamMesh->SetWorldScale3D(FVector(Length / 100.0f, ThicknessScale, ThicknessScale));
		BeamMesh->SetVisibility(true);
	}
}

void AAscensionBossBase::SetHazardVisualsHidden()
{
	if (ActiveBeamAudioComp != nullptr)
	{
		ActiveBeamAudioComp->Stop();
		ActiveBeamAudioComp = nullptr;
	}
	if (ShockwaveRingMesh != nullptr)
	{
		ShockwaveRingMesh->SetVisibility(false);
	}
	if (BeamMesh != nullptr)
	{
		BeamMesh->SetVisibility(false);
	}
}

void AAscensionBossBase::SetTopCoreExposed(bool bExposed)
{
	bTopCoreExposed = bExposed;

	if (TopCoreMesh != nullptr)
	{
		TopCoreMesh->SetRelativeLocation(bExposed ? TopCoreOpenRelLocation : TopCoreClosedRelLocation);
		TopCoreMesh->SetVisibility(bExposed);
		TopCoreMesh->SetCollisionEnabled(bExposed ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}

	if (TopCoreShieldMesh != nullptr)
	{
		TopCoreShieldMesh->SetRelativeLocation(bExposed ? TopShieldOpenRelLocation : TopShieldClosedRelLocation);
		TopCoreShieldMesh->SetRelativeScale3D(bExposed ? FVector(0.75f, 0.75f, 0.45f) : FVector(1.55f, 1.55f, 0.72f));
	}
}

void AAscensionBossBase::ApplyPhaseTransitionPushback()
{
	AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (PlayerChar == nullptr || PlayerChar->IsDead())
	{
		return;
	}

	const FVector Delta = PlayerChar->GetActorLocation() - GetActorLocation();
	if (Delta.Size2D() <= PhaseTransitionPushbackRadius)
	{
		FVector PushDir = Delta.GetSafeNormal2D();
		if (PushDir.IsNearlyZero())
		{
			PushDir = FVector::ForwardVector;
		}
		const FVector LaunchVel = PushDir * PhaseTransitionPushbackImpulse + FVector(0.0f, 0.0f, 340.0f);
		PlayerChar->LaunchCharacter(LaunchVel, true, true);
	}
}

void AAscensionBossBase::SpawnPhase2Drones(int32 CountToSpawn)
{
	UWorld* World = GetWorld();
	if (World == nullptr || DroneSpawnClass == nullptr || CurrentState == EBossState::Defeated || CurrentState == EBossState::Dormant)
	{
		return;
	}

	World->GetTimerManager().ClearTimer(DroneReplenishTimerHandle);

	const FVector BossLoc = GetActorLocation();
	const FRotator BossRot = GetActorRotation();
	const int32 DesiredCount = FMath::Clamp(CountToSpawn, 1, FMath::Max(1, Phase2DroneOffsets.Num()));

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	for (int32 i = 0; i < DesiredCount; ++i)
	{
		const FVector LocalOffset = Phase2DroneOffsets.IsValidIndex(i)
			? Phase2DroneOffsets[i]
			: FVector(450.0f, (i - 1) * 480.0f, 440.0f);
		const FVector SpawnLoc = BossLoc + BossRot.RotateVector(LocalOffset);

		if (ASkyDroneEnemy* NewDrone = World->SpawnActor<ASkyDroneEnemy>(DroneSpawnClass, SpawnLoc, BossRot, SpawnParams))
		{
			NewDrone->bAutoRespawn = false;
			NewDrone->bDestroyOnPlayerRespawnIfNonRespawning = true;
			NewDrone->HoverPhaseOffset = static_cast<float>(i) * 1.4f;
			NewDrone->OnDroneDestroyed.AddUniqueDynamic(this, &AAscensionBossBase::HandleSpawnedDroneDestroyed);
			SpawnedDrones.Add(NewDrone);
		}
	}
}

void AAscensionBossBase::HandleSpawnedDroneDestroyed(ASkyDroneEnemy* DestroyedDrone)
{
	SpawnedDrones.RemoveAll([DestroyedDrone](const TWeakObjectPtr<ASkyDroneEnemy>& Ptr)
	{
		const ASkyDroneEnemy* Drone = Ptr.Get();
		return Drone == nullptr || Drone == DestroyedDrone || Drone->IsDead() || Drone->IsActorBeingDestroyed();
	});

	if (CurrentPhase >= 2 && IsEncounterActive() && SpawnedDrones.Num() == 0)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(DroneReplenishTimerHandle);
			World->GetTimerManager().SetTimer(
				DroneReplenishTimerHandle,
				this,
				&AAscensionBossBase::TryReplenishDrones,
				FMath::Max(1.0f, DroneReplenishInterval),
				false);
		}
	}
}

void AAscensionBossBase::TryReplenishDrones()
{
	if (CurrentPhase >= 2 && IsEncounterActive() && SpawnedDrones.Num() == 0)
	{
		SpawnPhase2Drones(FMath::Max(1, Phase2DroneOffsets.Num()));
	}
}

void AAscensionBossBase::CleanupAddsAndHazards()
{
	SetHazardVisualsHidden();

	if (ActiveIntroAudioComp != nullptr)
	{
		ActiveIntroAudioComp->Stop();
		ActiveIntroAudioComp = nullptr;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DroneReplenishTimerHandle);
	}

	for (const TWeakObjectPtr<ASkyDroneEnemy>& DronePtr : SpawnedDrones)
	{
		if (ASkyDroneEnemy* Drone = DronePtr.Get())
		{
			Drone->OnDroneDestroyed.RemoveDynamic(this, &AAscensionBossBase::HandleSpawnedDroneDestroyed);
			if (IsValid(Drone) && !Drone->IsActorBeingDestroyed())
			{
				Drone->Destroy();
			}
		}
	}
	SpawnedDrones.Reset();
}

void AAscensionBossBase::HandleBossDefeated()
{
	if (CurrentState == EBossState::Defeated)
	{
		return;
	}

	CurrentHealth = 0.0f;
	CurrentState = EBossState::Defeated;
	Tags.AddUnique(FName(TEXT("Dead")));

	if (CombatTargetComp != nullptr)
	{
		CombatTargetComp->MarkDead(true);
		CombatTargetComp->bCanBeGrappled = false;
	}

	CleanupAddsAndHazards();

	SetActorEnableCollision(false);
	if (RotatingBodyPivot != nullptr)
	{
		RotatingBodyPivot->AddLocalRotation(FRotator(-28.0f, 18.0f, 12.0f));
		RotatingBodyPivot->AddLocalOffset(FVector(0.0f, 0.0f, -55.0f));
	}

	UpdateDynamicMaterials(0.0f);

	UWorld* World = GetWorld();
	const FVector BossLoc = GetActorLocation();
	if (World != nullptr)
	{
		if (DefeatVFX != nullptr)
		{
			if (UNiagaraComponent* VFX = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				World, DefeatVFX.Get(), BossLoc + FVector(0.0f, 0.0f, 200.0f)))
			{
				VFX->SetAffectDynamicIndirectLighting(false);
			}
		}
		if (DefeatSFX != nullptr)
		{
			UGameplayStatics::PlaySoundAtLocation(this, DefeatSFX.Get(), BossLoc, 1.2f, 0.45f);
		}
	}

	if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		PlayerChar->SetBossCinematicState(false, nullptr);
	}

	if (const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
		{
			HUD->SetCinematicRevealMode(false);
			HUD->ClearTrackedBoss();
			HUD->SetDemoComplete(true);
		}
	}

	if (UAscensionCloudSubsystem* Cloud = UAscensionCloudSubsystem::Get(this))
	{
		Cloud->NotifyBossDefeated(BossDisplayName.ToString());
	}

	OnBossDefeated.Broadcast();
}

void AAscensionBossBase::HandlePlayerRespawned()
{
	if (CurrentState == EBossState::Defeated)
	{
		ResetBossForFullReplay();
	}
	else
	{
		ResetBoss();
	}
}

void AAscensionBossBase::UpdateDynamicMaterials(float DeltaTime)
{
	if (HitFlashRemaining > 0.0f)
	{
		HitFlashRemaining = FMath::Max(0.0f, HitFlashRemaining - DeltaTime);
	}

	const float FlashAlpha = HitFlashDuration > KINDA_SMALL_NUMBER
		? FMath::Clamp(HitFlashRemaining / HitFlashDuration, 0.0f, 1.0f)
		: 0.0f;

	float IntroGlowFactor = 1.0f;
	if (CurrentState == EBossState::Dormant)
	{
		IntroGlowFactor = 0.05f;
	}
	else if (CurrentState == EBossState::IntroReveal)
	{
		const float RevealAlpha = FMath::Clamp(StateElapsed / FMath::Max(0.8f, IntroRevealDuration), 0.0f, 1.0f);
		IntroGlowFactor = FMath::Lerp(0.08f, 1.45f, FMath::InterpEaseIn(0.0f, 1.0f, RevealAlpha, 2.0f));
	}

	if (FlankWeakPointMID != nullptr)
	{
		const float FlankGlow = (CurrentState == EBossState::Defeated)
			? 0.15f
			: (WeakPointGlowIntensity * IntroGlowFactor + FlashAlpha * 1.4f);
		FlankWeakPointMID->SetVectorParameterValue(TEXT("EmissiveColor"), FLinearColor(1.0f, 0.56f, 0.10f, 1.0f));
		FlankWeakPointMID->SetScalarParameterValue(TEXT("GlowIntensity"), FlankGlow);
		FlankWeakPointMID->SetScalarParameterValue(TEXT("HitFlash"), FlashAlpha);
	}

	if (TopCoreMID != nullptr)
	{
		const float CoreGlow = (CurrentState == EBossState::Defeated || !bTopCoreExposed)
			? 0.15f
			: (WeakPointGlowIntensity * 1.15f + FlashAlpha * 1.6f);
		TopCoreMID->SetVectorParameterValue(TEXT("EmissiveColor"), FLinearColor(0.22f, 0.92f, 1.0f, 1.0f));
		TopCoreMID->SetScalarParameterValue(TEXT("GlowIntensity"), CoreGlow);
		TopCoreMID->SetScalarParameterValue(TEXT("HitFlash"), FlashAlpha);
	}
}

void AAscensionBossBase::PushBossHUDStatus() const
{
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	AAscensionHUD* HUD = PC != nullptr ? Cast<AAscensionHUD>(PC->GetHUD()) : nullptr;
	if (HUD == nullptr || CurrentState == EBossState::Dormant || CurrentState == EBossState::IntroReveal || CurrentState == EBossState::Defeated)
	{
		return;
	}

	FText StatusText = NSLOCTEXT("Ascension", "BossStatusDefault", "FLANK WEAK POINTS");
	switch (CurrentState)
	{
	case EBossState::TelegraphShockwave:
	case EBossState::ShockwaveActive:
		StatusText = NSLOCTEXT("Ascension", "BossStatusShockwave", "SHOCKWAVE - JUMP OR WALL RUN");
		break;
	case EBossState::TelegraphBeam:
	case EBossState::BeamSweepActive:
		StatusText = NSLOCTEXT("Ascension", "BossStatusBeam", "BEAM SWEEP - SLIDE OR TAKE COVER");
		break;
	case EBossState::PhaseTransition:
		StatusText = NSLOCTEXT("Ascension", "BossStatusPhase2", "PHASE 2 - TOP CORE EXPOSED");
		break;
	default:
		if (CurrentPhase >= 2)
		{
			StatusText = NSLOCTEXT("Ascension", "BossStatusCoreOpen", "TOP CORE EXPOSED");
		}
		break;
	}

	HUD->UpdateBossHealth(CurrentHealth, MaxHealth, CurrentPhase, StatusText);
}
