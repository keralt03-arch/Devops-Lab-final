// Copyright Epic Games, Inc. All Rights Reserved.

#include "SkyDroneEnemy.h"
#include "AscensionCharacter.h"
#include "AscensionHUD.h"
#include "AscensionVFXHelper.h"
#include "CombatTargetComponent.h"
#include "Components/AudioComponent.h"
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

	LeftNacelleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LeftNacelleMesh"));
	LeftNacelleMesh->SetupAttachment(VisualPivot);
	LeftNacelleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LeftNacelleMesh->SetRelativeLocationAndRotation(FVector(0.0f, -58.0f, -6.0f), FRotator(0.0f, 0.0f, -14.0f));
	LeftNacelleMesh->SetRelativeScale3D(FVector(0.55f, 0.24f, 0.24f));

	RightNacelleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RightNacelleMesh"));
	RightNacelleMesh->SetupAttachment(VisualPivot);
	RightNacelleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RightNacelleMesh->SetRelativeLocationAndRotation(FVector(0.0f, 58.0f, -6.0f), FRotator(0.0f, 0.0f, 14.0f));
	RightNacelleMesh->SetRelativeScale3D(FVector(0.55f, 0.24f, 0.24f));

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
		LeftNacelleMesh->SetStaticMesh(CubeMeshFinder.Object);
		RightNacelleMesh->SetStaticMesh(CubeMeshFinder.Object);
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

	if (ThrusterPlumeVFX != nullptr)
	{
		if (LeftNacelleMesh != nullptr && LeftThrusterVFXComp == nullptr)
		{
			LeftThrusterVFXComp = UAscensionVFXLibrary::SpawnLumenSafeNiagaraAttached(
				ThrusterPlumeVFX.Get(),
				LeftNacelleMesh.Get(),
				NAME_None,
				FVector(0.0f, 0.0f, -18.0f),
				FRotator(-90.0f, 0.0f, 0.0f),
				FVector(0.45f),
				false);
		}
		if (RightNacelleMesh != nullptr && RightThrusterVFXComp == nullptr)
		{
			RightThrusterVFXComp = UAscensionVFXLibrary::SpawnLumenSafeNiagaraAttached(
				ThrusterPlumeVFX.Get(),
				RightNacelleMesh.Get(),
				NAME_None,
				FVector(0.0f, 0.0f, -18.0f),
				FRotator(-90.0f, 0.0f, 0.0f),
				FVector(0.45f),
				false);
		}
	}

	if (HoverHumSFX != nullptr && VisualPivot != nullptr && HoverHumAudioComp == nullptr)
	{
		HoverHumAudioComp = UGameplayStatics::SpawnSoundAttached(HoverHumSFX.Get(), VisualPivot.Get());
		if (HoverHumAudioComp != nullptr)
		{
			HoverHumAudioComp->SetVolumeMultiplier(0.35f);
		}
	}

	ResetDrone();
	bHasCompletedInitialSpawn = true;
}

void ASkyDroneEnemy::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HoverHumAudioComp != nullptr)
	{
		HoverHumAudioComp->Stop();
		HoverHumAudioComp = nullptr;
	}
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

		if (VisualPivot != nullptr)
		{
			const float VelSign = bPatrolSymmetricAroundSpawn
				? FMath::Cos(MovementElapsed * PatrolSpeed)
				: FMath::Sin(MovementElapsed * PatrolSpeed);
			const FRotator BankRot(0.0f, 0.0f, FMath::Clamp(VelSign * 11.0f, -12.0f, 12.0f));
			VisualPivot->SetRelativeRotation(FMath::RInterpTo(VisualPivot->GetRelativeRotation(), BankRot, DeltaTime, 6.0f));
		}
	}

	SetActorLocation(TargetLocation, false, nullptr, ETeleportType::TeleportPhysics);

	if (ThrusterRingMesh != nullptr)
	{
		ThrusterRingMesh->AddLocalRotation(FRotator(0.0f, 135.0f * DeltaTime, 0.0f));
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
		VisualPivot->SetRelativeScale3D(FVector(1.16f));
		VisualPivot->AddLocalRotation(FRotator(FMath::RandRange(-9.0f, 9.0f), 0.0f, FMath::RandRange(-11.0f, 11.0f)));
	}
	if (AppliedDamage >= 35.0f && GetWorld() != nullptr)
	{
		AAscensionStylizedFXActor::SpawnExpandingRing(
			GetWorld(),
			GetActorLocation(),
			FRotator::ZeroRotator,
			FLinearColor(1.0f, 0.78f, 0.16f, 1.0f),
			14.0f,
			96.0f,
			4.0f,
			0.18f);
		if (CritFlareVFX != nullptr)
		{
			UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(this, CritFlareVFX.Get(), GetActorLocation());
		}
	}
	UpdateVisualFeedback(0.0f);

	if (CurrentHealth <= 0.0f)
	{
		HandleDroneDestroyed(EventInstigator, DamageCauser);
	}
	else if (HitSFX != nullptr && GetWorld() != nullptr)
	{
		UGameplayStatics::PlaySoundAtLocation(this, HitSFX.Get(), GetActorLocation(), 0.85f, FMath::RandRange(0.95f, 1.08f));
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

	if (LeftThrusterVFXComp != nullptr)
	{
		LeftThrusterVFXComp->Deactivate();
	}
	if (RightThrusterVFXComp != nullptr)
	{
		RightThrusterVFXComp->Deactivate();
	}
	if (HoverHumAudioComp != nullptr && HoverHumAudioComp->IsPlaying())
	{
		HoverHumAudioComp->Stop();
	}

	if (AAscensionCharacter* PlayerChar = Cast<AAscensionCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		PlayerChar->RecordDroneShattered();
	}

	UWorld* World = GetWorld();
	const FVector DeathLocation = GetActorLocation();
	if (World != nullptr)
	{
		AAscensionStylizedFXActor::SpawnExpandingRing(
			World,
			DeathLocation,
			FRotator::ZeroRotator,
			FLinearColor(1.0f, 0.56f, 0.14f, 1.0f),
			18.0f,
			155.0f,
			7.0f,
			0.26f);
		if (DeathVFX != nullptr)
		{
			UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(this, DeathVFX.Get(), DeathLocation, GetActorRotation());
		}

		if (DeathSFX != nullptr)
		{
			UGameplayStatics::PlaySoundAtLocation(this, DeathSFX.Get(), DeathLocation, 0.95f, FMath::RandRange(0.93f, 1.07f));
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

	if (LeftThrusterVFXComp != nullptr)
	{
		LeftThrusterVFXComp->Activate(true);
	}
	if (RightThrusterVFXComp != nullptr)
	{
		RightThrusterVFXComp->Activate(true);
	}
	if (HoverHumAudioComp != nullptr && !HoverHumAudioComp->IsPlaying())
	{
		HoverHumAudioComp->Play();
	}

	if (bHasCompletedInitialSpawn && GetWorld() != nullptr)
	{
		AAscensionStylizedFXActor::SpawnExpandingRing(
			GetWorld(),
			GetActorLocation(),
			FRotator::ZeroRotator,
			FLinearColor(0.18f, 0.94f, 1.0f, 1.0f),
			12.0f,
			115.0f,
			5.0f,
			0.26f);
		if (SpawnPulseVFX != nullptr)
		{
			UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(this, SpawnPulseVFX.Get(), GetActorLocation());
		}
	}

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
	const float BreathPulse = 1.0f + 0.24f * FMath::Sin(MovementElapsed * 4.2f + HoverPhaseOffset);
	const float Glow = BaseGlowIntensity * BreathPulse + FlashAlpha * 6.0f;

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
