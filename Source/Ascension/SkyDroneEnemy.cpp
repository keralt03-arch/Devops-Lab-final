// Copyright Epic Games, Inc. All Rights Reserved.

#include "SkyDroneEnemy.h"
#include "AscensionCharacter.h"
#include "AscensionHUD.h"
#include "CombatTargetComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "WeaponBase.h"

ASkyDroneEnemy::ASkyDroneEnemy()
{
	PrimaryActorTick.bCanEverTick = true;

	Tags.AddUnique(FName(TEXT("GrapplePoint")));

	CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphere"));
	RootComponent = CollisionSphere;
	CollisionSphere->InitSphereRadius(60.0f);
	CollisionSphere->SetCollisionObjectType(ECC_WorldDynamic);
	CollisionSphere->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	CollisionSphere->SetCollisionResponseToAllChannels(ECR_Block);
	CollisionSphere->SetSimulatePhysics(false);
	CollisionSphere->SetEnableGravity(false);
	CollisionSphere->CanCharacterStepUpOn = ECB_No;

	VisualPivot = CreateDefaultSubobject<USceneComponent>(TEXT("VisualPivot"));
	VisualPivot->SetupAttachment(CollisionSphere);

	ChassisMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ChassisMesh"));
	ChassisMesh->SetupAttachment(VisualPivot);
	ChassisMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ChassisMesh->SetRelativeScale3D(FVector(0.85f, 1.30f, 0.28f));

	ThrusterRingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ThrusterRingMesh"));
	ThrusterRingMesh->SetupAttachment(VisualPivot);
	ThrusterRingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ThrusterRingMesh->SetCastShadow(false);
	ThrusterRingMesh->SetAffectDynamicIndirectLighting(false);
	ThrusterRingMesh->SetAffectDistanceFieldLighting(false);
	ThrusterRingMesh->SetRelativeScale3D(FVector(1.05f, 1.05f, 0.08f));

	WeakPointCoreMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeakPointCoreMesh"));
	WeakPointCoreMesh->SetupAttachment(VisualPivot);
	WeakPointCoreMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	WeakPointCoreMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	WeakPointCoreMesh->SetCastShadow(false);
	WeakPointCoreMesh->SetAffectDynamicIndirectLighting(false);
	WeakPointCoreMesh->SetAffectDistanceFieldLighting(false);
	WeakPointCoreMesh->SetRelativeScale3D(FVector(0.58f, 0.58f, 0.58f));
	WeakPointCoreMesh->ComponentTags.AddUnique(FName(TEXT("WeakPoint")));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMeshFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMeshFinder.Succeeded())
	{
		WeakPointCoreMesh->SetStaticMesh(SphereMeshFinder.Object);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMeshFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderMeshFinder.Succeeded())
	{
		ThrusterRingMesh->SetStaticMesh(CylinderMeshFinder.Object);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMeshFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMeshFinder.Succeeded())
	{
		ChassisMesh->SetStaticMesh(CubeMeshFinder.Object);
	}

	CombatTargetComp = CreateDefaultSubobject<UCombatTargetComponent>(TEXT("CombatTarget"));
	CombatTargetComp->bCanBeGrappled = true;
	CombatTargetComp->bGrantsMeleeBounce = true;
	CombatTargetComp->WeakPointTag = FName(TEXT("WeakPoint"));
	CombatTargetComp->WeakPointDamageMultiplier = 2.0f;
	CombatTargetComp->GrappleAttachComponent = WeakPointCoreMesh;
	CombatTargetComp->WeakPointCoreComponent = WeakPointCoreMesh;
	CombatTargetComp->WeakPointCoreFallbackRadius = 30.0f;
}

void ASkyDroneEnemy::BeginPlay()
{
	Super::BeginPlay();

	Tags.AddUnique(FName(TEXT("GrapplePoint")));
	SpawnAnchorLocation = GetActorLocation();
	bHasCapturedSpawnAnchor = true;

	if (WeakPointCoreMesh != nullptr)
	{
		WeakPointCoreMesh->SetCastShadow(false);
		WeakPointCoreMesh->SetAffectDynamicIndirectLighting(false);
		WeakPointCoreMesh->SetAffectDistanceFieldLighting(false);
		WeakPointCoreMesh->ComponentTags.AddUnique(FName(TEXT("WeakPoint")));
		if (UMaterialInterface* CoreMat = WeakPointCoreMesh->GetMaterial(0))
		{
			CoreMID = WeakPointCoreMesh->CreateDynamicMaterialInstance(0, CoreMat);
		}
	}

	if (ThrusterRingMesh != nullptr)
	{
		ThrusterRingMesh->SetCastShadow(false);
		ThrusterRingMesh->SetAffectDynamicIndirectLighting(false);
		ThrusterRingMesh->SetAffectDistanceFieldLighting(false);
		if (UMaterialInterface* RingMat = ThrusterRingMesh->GetMaterial(0))
		{
			RingMID = ThrusterRingMesh->CreateDynamicMaterialInstance(0, RingMat);
		}
	}

	if (CombatTargetComp != nullptr)
	{
		CombatTargetComp->GrappleAttachComponent = WeakPointCoreMesh;
		CombatTargetComp->WeakPointCoreComponent = WeakPointCoreMesh;
	}

	if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		PlayerChar->OnPlayerRespawned.AddUniqueDynamic(this, &ASkyDroneEnemy::HandlePlayerRespawned);
	}

	ResetDrone();
}

void ASkyDroneEnemy::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RespawnTimerHandle);
	}
	if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		PlayerChar->OnPlayerRespawned.RemoveDynamic(this, &ASkyDroneEnemy::HandlePlayerRespawned);
	}
	Super::EndPlay(EndPlayReason);
}

void ASkyDroneEnemy::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bIsDead || !bHasCapturedSpawnAnchor)
	{
		return;
	}

	MovementElapsed += DeltaTime;

	FVector TargetLocation = SpawnAnchorLocation;
	if (HoverAmplitude > 0.0f)
	{
		TargetLocation.Z += FMath::Sin(MovementElapsed * HoverSpeed + HoverPhaseOffset) * HoverAmplitude;
	}

	if (bEnablePatrol && !PatrolOffset.IsNearlyZero())
	{
		const float Alpha = bPatrolSymmetricAroundSpawn
			? (0.5f * FMath::Sin(MovementElapsed * PatrolSpeed))
			: (0.5f * (1.0f - FMath::Cos(MovementElapsed * PatrolSpeed)));
		TargetLocation += PatrolOffset * Alpha;
	}

	SetActorLocation(TargetLocation, false, nullptr, ETeleportType::TeleportPhysics);

	if (ThrusterRingMesh != nullptr)
	{
		ThrusterRingMesh->AddLocalRotation(FRotator(0.0f, 110.0f * DeltaTime, 0.0f));
	}

	UpdateVisualFeedback(DeltaTime);
}

float ASkyDroneEnemy::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bIsDead || DamageAmount <= 0.0f)
	{
		return 0.0f;
	}

	float EffectiveDamage = DamageAmount;
	if (const AWeaponBase* WeaponCauser = Cast<AWeaponBase>(DamageCauser))
	{
		if (!WeaponCauser->IsHeld())
		{
			EffectiveDamage *= ThrownWeaponDamageMultiplier;
		}
	}

	const float AppliedDamage = Super::TakeDamage(EffectiveDamage, DamageEvent, EventInstigator, DamageCauser);
	if (AppliedDamage <= 0.0f)
	{
		return 0.0f;
	}

	CurrentHealth = FMath::Clamp(CurrentHealth - AppliedDamage, 0.0f, MaxHealth);
	HitFlashRemaining = HitFlashDuration;

	if (VisualPivot != nullptr)
	{
		VisualPivot->SetRelativeScale3D(FVector(1.14f));
	}
	UpdateVisualFeedback(0.0f);

	if (CurrentHealth <= 0.0f)
	{
		HandleDroneDestroyed(EventInstigator, DamageCauser);
	}
	else if (HitSFX != nullptr && GetWorld() != nullptr)
	{
		UGameplayStatics::PlaySoundAtLocation(this, HitSFX.Get(), GetActorLocation());
	}

	return AppliedDamage;
}

void ASkyDroneEnemy::HandleDroneDestroyed(AController* KillerController, AActor* DamageCauser)
{
	if (bIsDead)
	{
		return;
	}

	bIsDead = true;
	HitFlashRemaining = 0.0f;
	Tags.AddUnique(FName(TEXT("Dead")));

	if (CombatTargetComp != nullptr)
	{
		CombatTargetComp->MarkDead(true);
		CombatTargetComp->bCanBeGrappled = false;
	}

	// Disable collision & visibility immediately so active grapples detach cleanly mid-air.
	if (CollisionSphere != nullptr)
	{
		CollisionSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (WeakPointCoreMesh != nullptr)
	{
		WeakPointCoreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	SetActorEnableCollision(false);
	SetActorHiddenInGame(true);
	SetActorTickEnabled(false);

	UWorld* World = GetWorld();
	const FVector DeathLocation = GetActorLocation();
	if (World != nullptr)
	{
		if (DeathVFX != nullptr)
		{
			if (UNiagaraComponent* VFXComp = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				World, DeathVFX.Get(), DeathLocation, GetActorRotation()))
			{
				VFXComp->SetAffectDynamicIndirectLighting(false);
			}
		}
		else
		{
			DrawDebugSphere(World, DeathLocation, 68.0f, 12, FColor(255, 165, 35), false, 0.20f, 0, 2.0f);
		}

		if (DeathSFX != nullptr)
		{
			UGameplayStatics::PlaySoundAtLocation(this, DeathSFX.Get(), DeathLocation);
		}

		// AWeaponBase and AAscensionCharacter::MeleeInputStarted already emit hitmarkers with exact hit-zone data.
		const bool bHandledByKnownCauser = DamageCauser != nullptr
			&& (DamageCauser->IsA<AWeaponBase>() || DamageCauser->IsA<AAscensionCharacter>());
		if (!bHandledByKnownCauser)
		{
			if (const APlayerController* PC = Cast<APlayerController>(KillerController))
			{
				if (AAscensionHUD* HUD = Cast<AAscensionHUD>(PC->GetHUD()))
				{
					HUD->TriggerHitmarker(ECombatHitResult::Normal, true);
				}
			}
		}

		if (bAutoRespawn)
		{
			World->GetTimerManager().ClearTimer(RespawnTimerHandle);
			World->GetTimerManager().SetTimer(
				RespawnTimerHandle,
				this,
				&ASkyDroneEnemy::ResetDrone,
				FMath::Max(0.1f, RespawnDelay),
				false);
		}
	}

	OnDroneDestroyed.Broadcast(this);
}

void ASkyDroneEnemy::ResetDrone()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RespawnTimerHandle);
	}

	bIsDead = false;
	CurrentHealth = MaxHealth;
	MovementElapsed = 0.0f;
	HitFlashRemaining = 0.0f;
	Tags.Remove(FName(TEXT("Dead")));
	Tags.AddUnique(FName(TEXT("GrapplePoint")));

	if (bHasCapturedSpawnAnchor)
	{
		SetActorLocation(SpawnAnchorLocation, false, nullptr, ETeleportType::TeleportPhysics);
	}

	if (CombatTargetComp != nullptr)
	{
		CombatTargetComp->MarkDead(false);
		CombatTargetComp->bCanBeGrappled = true;
	}

	if (VisualPivot != nullptr)
	{
		VisualPivot->SetRelativeScale3D(FVector::OneVector);
	}

	if (CollisionSphere != nullptr)
	{
		CollisionSphere->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	if (WeakPointCoreMesh != nullptr)
	{
		WeakPointCoreMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	}

	SetActorEnableCollision(true);
	SetActorHiddenInGame(false);
	SetActorTickEnabled(true);
	UpdateVisualFeedback(0.0f);
}

void ASkyDroneEnemy::HandlePlayerRespawned()
{
	if (bAutoRespawn)
	{
		ResetDrone();
	}
	else if (bDestroyOnPlayerRespawnIfNonRespawning)
	{
		Destroy();
	}
}

void ASkyDroneEnemy::UpdateVisualFeedback(float DeltaTime)
{
	if (HitFlashRemaining > 0.0f)
	{
		HitFlashRemaining = FMath::Max(0.0f, HitFlashRemaining - DeltaTime);
	}

	if (VisualPivot != nullptr)
	{
		const FVector NewScale = FMath::VInterpTo(VisualPivot->GetRelativeScale3D(), FVector::OneVector, DeltaTime, 16.0f);
		VisualPivot->SetRelativeScale3D(NewScale);
	}

	const float FlashAlpha = HitFlashDuration > KINDA_SMALL_NUMBER
		? FMath::Clamp(HitFlashRemaining / HitFlashDuration, 0.0f, 1.0f)
		: 0.0f;
	const float Glow = BaseGlowIntensity + FlashAlpha * 4.0f;

	if (CoreMID != nullptr)
	{
		CoreMID->SetScalarParameterValue(TEXT("GlowIntensity"), Glow);
		CoreMID->SetScalarParameterValue(TEXT("HitFlash"), FlashAlpha);
		CoreMID->SetScalarParameterValue(TEXT("EmissiveIntensity"), Glow);
	}
	if (RingMID != nullptr)
	{
		RingMID->SetScalarParameterValue(TEXT("GlowIntensity"), Glow * 0.85f);
		RingMID->SetScalarParameterValue(TEXT("HitFlash"), FlashAlpha);
	}
}
