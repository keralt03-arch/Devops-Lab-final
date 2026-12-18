// Copyright Epic Games, Inc. All Rights Reserved.

#include "AscensionVFXHelper.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

#if WITH_EDITOR
#include "NiagaraSpriteRendererProperties.h"
#include "UObject/UObjectHash.h"
#endif

AAscensionStylizedFXActor::AAscensionStylizedFXActor()
{
	PrimaryActorTick.bCanEverTick = true;
	SetCanBeDamaged(false);

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	PrimaryMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PrimaryMesh"));
	PrimaryMesh->SetupAttachment(SceneRoot);
	PrimaryMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PrimaryMesh->SetCastShadow(false);
	PrimaryMesh->SetAffectDynamicIndirectLighting(false);
	PrimaryMesh->SetAffectDistanceFieldLighting(false);
	PrimaryMesh->SetVisibility(false);

	SegmentedArcMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("SegmentedArcMesh"));
	SegmentedArcMesh->SetupAttachment(SceneRoot);
	SegmentedArcMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SegmentedArcMesh->SetCastShadow(false);
	SegmentedArcMesh->SetAffectDynamicIndirectLighting(false);
	SegmentedArcMesh->SetAffectDistanceFieldLighting(false);
	SegmentedArcMesh->SetBoundsScale(8.0f);
	SegmentedArcMesh->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded())
	{
		PrimaryMesh->SetStaticMesh(CubeFinder.Object);
		SegmentedArcMesh->SetStaticMesh(CubeFinder.Object);
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> EmissiveFinder(TEXT("/Game/FirstPerson/Materials/M_DroneEmissive.M_DroneEmissive"));
	if (EmissiveFinder.Succeeded())
	{
		EmissiveBaseMat = EmissiveFinder.Object;
		PrimaryMesh->SetMaterial(0, EmissiveBaseMat.Get());
		SegmentedArcMesh->SetMaterial(0, EmissiveBaseMat.Get());
	}
}

void AAscensionStylizedFXActor::ApplyGlowColor(const FLinearColor& InColor, float GlowStrength)
{
	if (EmissiveBaseMat == nullptr)
	{
		return;
	}
	if (FXMID == nullptr)
	{
		FXMID = UMaterialInstanceDynamic::Create(EmissiveBaseMat.Get(), this);
		if (PrimaryMesh != nullptr)
		{
			PrimaryMesh->SetMaterial(0, FXMID.Get());
		}
		if (SegmentedArcMesh != nullptr)
		{
			SegmentedArcMesh->SetMaterial(0, FXMID.Get());
		}
	}
	if (FXMID != nullptr)
	{
		FXMID->SetVectorParameterValue(TEXT("EmissiveColor"), InColor);
		FXMID->SetScalarParameterValue(TEXT("GlowIntensity"), GlowStrength);
		FXMID->SetScalarParameterValue(TEXT("HitFlash"), 0.0f);
	}
}

void AAscensionStylizedFXActor::SpawnTracerStreak(
	UWorld* World,
	const FVector& Start,
	const FVector& End,
	const FLinearColor& Color,
	float Thickness,
	float Duration)
{
	if (World == nullptr || FVector::DistSquared(Start, End) < 25.0f)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AAscensionStylizedFXActor* FX = World->SpawnActor<AAscensionStylizedFXActor>(Start, FRotator::ZeroRotator, Params))
	{
		FX->InitTracer(Start, End, Color, Thickness, Duration);
	}
}

void AAscensionStylizedFXActor::SpawnEjectedShell(UWorld* World, const FVector& EjectLocation, const FRotator& EjectBasis)
{
	if (World == nullptr)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AAscensionStylizedFXActor* FX = World->SpawnActor<AAscensionStylizedFXActor>(EjectLocation, EjectBasis, Params))
	{
		FX->InitShell(EjectLocation, EjectBasis);
	}
}

void AAscensionStylizedFXActor::SpawnKatanaSlashArc(
	UWorld* World,
	const FVector& CenterLocation,
	const FRotator& SlashPlaneRotation,
	bool bLeftToRight,
	const FLinearColor& Color,
	float ArcRadius,
	float Duration)
{
	if (World == nullptr)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AAscensionStylizedFXActor* FX = World->SpawnActor<AAscensionStylizedFXActor>(CenterLocation, SlashPlaneRotation, Params))
	{
		FX->InitSlashArc(CenterLocation, SlashPlaneRotation, bLeftToRight, Color, ArcRadius, Duration);
	}
}

void AAscensionStylizedFXActor::SpawnExpandingRing(
	UWorld* World,
	const FVector& Location,
	const FRotator& Rotation,
	const FLinearColor& Color,
	float StartRadius,
	float EndRadius,
	float RingHeight,
	float Duration)
{
	if (World == nullptr)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AAscensionStylizedFXActor* FX = World->SpawnActor<AAscensionStylizedFXActor>(Location, Rotation, Params))
	{
		FX->InitRing(Location, Rotation, Color, StartRadius, EndRadius, RingHeight, Duration);
	}
}

void AAscensionStylizedFXActor::InitTracer(
	const FVector& InStart,
	const FVector& InEnd,
	const FLinearColor& InColor,
	float InThickness,
	float InDuration)
{
	Kind = EAscensionFXKind::TracerStreak;
	StartPoint = InStart;
	EndPoint = InEnd;
	BaseColor = InColor;
	Thickness = FMath::Max(0.6f, InThickness);
	Duration = FMath::Max(0.03f, InDuration);
	Elapsed = 0.0f;

	ApplyGlowColor(BaseColor, 2.35f);
	if (PrimaryMesh != nullptr)
	{
		const FVector Delta = EndPoint - StartPoint;
		const float Dist = FMath::Max(10.0f, Delta.Size());
		const float BoltLen = FMath::Min(Dist, 720.0f);
		PrimaryMesh->SetWorldLocationAndRotation(StartPoint + (Delta / Dist) * (BoltLen * 0.5f), Delta.Rotation());
		PrimaryMesh->SetWorldScale3D(FVector(BoltLen / 100.0f, Thickness / 100.0f, Thickness / 100.0f));
		PrimaryMesh->SetVisibility(true);
	}
}

void AAscensionStylizedFXActor::InitShell(const FVector& InLoc, const FRotator& InBasis)
{
	Kind = EAscensionFXKind::EjectedShell;
	BaseColor = FLinearColor(0.95f, 0.72f, 0.24f, 1.0f);
	Duration = 0.42f;
	Elapsed = 0.0f;

	const FVector Right = FRotationMatrix(InBasis).GetUnitAxis(EAxis::Y);
	const FVector Up = FRotationMatrix(InBasis).GetUnitAxis(EAxis::Z);
	const FVector Forward = FRotationMatrix(InBasis).GetUnitAxis(EAxis::X);
	Velocity = Right * FMath::RandRange(175.0f, 245.0f)
		+ Up * FMath::RandRange(135.0f, 195.0f)
		- Forward * FMath::RandRange(30.0f, 75.0f);
	AngularVel = FRotator(
		FMath::RandRange(-920.0f, 920.0f),
		FMath::RandRange(540.0f, 1180.0f),
		FMath::RandRange(-860.0f, 860.0f));

	ApplyGlowColor(BaseColor, 1.15f);
	if (PrimaryMesh != nullptr)
	{
		PrimaryMesh->SetWorldLocationAndRotation(InLoc, InBasis);
		PrimaryMesh->SetWorldScale3D(FVector(0.042f, 0.015f, 0.015f));
		PrimaryMesh->SetVisibility(true);
	}
}

void AAscensionStylizedFXActor::InitSlashArc(
	const FVector& InCenter,
	const FRotator& InRot,
	bool bInLeftToRight,
	const FLinearColor& InColor,
	float InRadius,
	float InDuration)
{
	Kind = EAscensionFXKind::KatanaCrescent;
	BaseColor = InColor;
	StartRadius = FMath::Max(25.0f, InRadius * 0.82f);
	EndRadius = FMath::Max(35.0f, InRadius * 1.14f);
	bSlashLeftToRight = bInLeftToRight;
	Duration = FMath::Max(0.08f, InDuration);
	Elapsed = 0.0f;

	SetActorLocationAndRotation(InCenter, InRot);
	ApplyGlowColor(BaseColor, 2.4f);

	if (SegmentedArcMesh != nullptr)
	{
		constexpr int32 ArcSegments = 16;
		SegmentedArcMesh->ClearInstances();
		for (int32 i = 0; i < ArcSegments; ++i)
		{
			SegmentedArcMesh->AddInstance(FTransform::Identity, false);
		}
		SegmentedArcMesh->SetVisibility(true);
	}
	Tick(0.0f);
}

void AAscensionStylizedFXActor::InitRing(
	const FVector& InLoc,
	const FRotator& InRot,
	const FLinearColor& InColor,
	float InStartR,
	float InEndR,
	float InHeight,
	float InDuration)
{
	Kind = EAscensionFXKind::ExpandingRing;
	BaseColor = InColor;
	StartRadius = FMath::Max(5.0f, InStartR);
	EndRadius = FMath::Max(StartRadius + 5.0f, InEndR);
	Thickness = FMath::Max(2.0f, InHeight);
	Duration = FMath::Max(0.08f, InDuration);
	Elapsed = 0.0f;

	SetActorLocationAndRotation(InLoc, InRot);
	ApplyGlowColor(BaseColor, 2.25f);

	if (SegmentedArcMesh != nullptr)
	{
		constexpr int32 RingSegments = 24;
		SegmentedArcMesh->ClearInstances();
		for (int32 i = 0; i < RingSegments; ++i)
		{
			SegmentedArcMesh->AddInstance(FTransform::Identity, false);
		}
		SegmentedArcMesh->SetVisibility(true);
	}
	Tick(0.0f);
}

void AAscensionStylizedFXActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	Elapsed += DeltaTime;
	if (Elapsed >= Duration)
	{
		Destroy();
		return;
	}

	const float Alpha = FMath::Clamp(Elapsed / FMath::Max(0.001f, Duration), 0.0f, 1.0f);
	const float Fade = 1.0f - FMath::Pow(Alpha, 1.5f);

	switch (Kind)
	{
	case EAscensionFXKind::TracerStreak:
	{
		if (PrimaryMesh != nullptr)
		{
			const FVector Delta = EndPoint - StartPoint;
			const float Dist = FMath::Max(10.0f, Delta.Size());
			const FVector Dir = Delta / Dist;
			const float BoltLen = FMath::Min(Dist, FMath::Lerp(780.0f, 220.0f, Alpha));
			const float TravelCenter = FMath::Lerp(BoltLen * 0.45f, Dist - BoltLen * 0.35f, FMath::InterpEaseOut(0.0f, 1.0f, Alpha, 1.8f));
			const float CurThick = FMath::Max(0.2f, Thickness * Fade);
			PrimaryMesh->SetWorldLocationAndRotation(StartPoint + Dir * FMath::Clamp(TravelCenter, 0.0f, Dist), Dir.Rotation());
			PrimaryMesh->SetWorldScale3D(FVector(BoltLen / 100.0f, CurThick / 100.0f, CurThick / 100.0f));
			ApplyGlowColor(BaseColor, 2.4f * Fade);
		}
		break;
	}
	case EAscensionFXKind::EjectedShell:
	{
		if (PrimaryMesh != nullptr)
		{
			Velocity.Z -= 980.0f * 1.4f * DeltaTime;
			PrimaryMesh->AddWorldOffset(Velocity * DeltaTime);
			PrimaryMesh->AddLocalRotation(AngularVel * DeltaTime);
		}
		break;
	}
	case EAscensionFXKind::KatanaCrescent:
	{
		if (SegmentedArcMesh != nullptr && SegmentedArcMesh->GetInstanceCount() > 0)
		{
			const int32 Count = SegmentedArcMesh->GetInstanceCount();
			const float Radius = FMath::Lerp(StartRadius, EndRadius, FMath::InterpEaseOut(0.0f, 1.0f, Alpha, 2.2f));
			const float SweepSign = bSlashLeftToRight ? 1.0f : -1.0f;
			const float CenterDeg = SweepSign * FMath::Lerp(-36.0f, 28.0f, FMath::InterpEaseOut(0.0f, 1.0f, Alpha, 2.4f));
			const float SpanDeg = 122.0f;
			TArray<FTransform> Transforms;
			Transforms.Reserve(Count);

			for (int32 i = 0; i < Count; ++i)
			{
				const float U = (static_cast<float>(i) + 0.5f) / static_cast<float>(Count);
				const float Taper = FMath::Sin(PI * U);
				const float AngleDeg = CenterDeg + SweepSign * (-SpanDeg * 0.5f + SpanDeg * U);
				const float AngleRad = FMath::DegreesToRadians(AngleDeg);
				const FVector LocalPos(FMath::Cos(AngleRad) * Radius, FMath::Sin(AngleRad) * Radius, 0.0f);
				const FRotator LocalRot(0.0f, AngleDeg + 90.0f, 0.0f);
				const float SegLen = (FMath::DegreesToRadians(SpanDeg) * Radius / static_cast<float>(Count)) * 1.18f;
				const float RadialWidth = FMath::Max(1.2f, 15.0f * Taper * Fade);
				const float BladeThin = FMath::Max(0.35f, 2.2f * Taper * Fade);
				Transforms.Emplace(LocalRot, LocalPos, FVector(SegLen / 100.0f, RadialWidth / 100.0f, BladeThin / 100.0f));
			}
			SegmentedArcMesh->BatchUpdateInstancesTransforms(0, Transforms, false, true, true);
			ApplyGlowColor(BaseColor, 2.5f * Fade);
		}
		break;
	}
	case EAscensionFXKind::ExpandingRing:
	{
		if (SegmentedArcMesh != nullptr && SegmentedArcMesh->GetInstanceCount() > 0)
		{
			const int32 Count = SegmentedArcMesh->GetInstanceCount();
			const float Radius = FMath::Lerp(StartRadius, EndRadius, FMath::InterpEaseOut(0.0f, 1.0f, Alpha, 2.1f));
			const float SegLen = (2.0f * PI * Radius / static_cast<float>(Count)) * 1.10f;
			const float RadialThick = FMath::Max(1.0f, Thickness * 1.4f * Fade);
			const float Height = FMath::Max(0.6f, Thickness * Fade);

			TArray<FTransform> Transforms;
			Transforms.Reserve(Count);
			for (int32 i = 0; i < Count; ++i)
			{
				const float AngleRad = (2.0f * PI * static_cast<float>(i)) / static_cast<float>(Count);
				const FVector LocalPos(FMath::Cos(AngleRad) * Radius, FMath::Sin(AngleRad) * Radius, 0.0f);
				const FRotator LocalRot(0.0f, FMath::RadiansToDegrees(AngleRad), 0.0f);
				Transforms.Emplace(LocalRot, LocalPos, FVector(RadialThick / 100.0f, SegLen / 100.0f, Height / 100.0f));
			}
			SegmentedArcMesh->BatchUpdateInstancesTransforms(0, Transforms, false, true, true);
			ApplyGlowColor(BaseColor, 2.2f * Fade);
		}
		break;
	}
	}
}

UNiagaraComponent* UAscensionVFXLibrary::SpawnLumenSafeNiagaraAtLocation(
	const UObject* WorldContextObject,
	UNiagaraSystem* SystemTemplate,
	FVector Location,
	FRotator Rotation,
	FVector Scale,
	bool bAutoDestroy)
{
	if (WorldContextObject == nullptr || SystemTemplate == nullptr)
	{
		return nullptr;
	}
	UWorld* World = WorldContextObject->GetWorld();
	if (World == nullptr)
	{
		return nullptr;
	}
	UNiagaraComponent* Comp = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
		World, SystemTemplate, Location, Rotation, Scale, bAutoDestroy, true);
	if (Comp != nullptr)
	{
		Comp->SetCastShadow(false);
		Comp->SetAffectDynamicIndirectLighting(false);
		Comp->SetAffectDistanceFieldLighting(false);
	}
	return Comp;
}

UNiagaraComponent* UAscensionVFXLibrary::SpawnLumenSafeNiagaraAttached(
	UNiagaraSystem* SystemTemplate,
	USceneComponent* AttachToComponent,
	FName AttachPointName,
	FVector Location,
	FRotator Rotation,
	FVector Scale,
	bool bAutoDestroy)
{
	if (SystemTemplate == nullptr || AttachToComponent == nullptr)
	{
		return nullptr;
	}
	UNiagaraComponent* Comp = UNiagaraFunctionLibrary::SpawnSystemAttached(
		SystemTemplate,
		AttachToComponent,
		AttachPointName,
		Location,
		Rotation,
		Scale,
		EAttachLocation::KeepRelativeOffset,
		bAutoDestroy,
		ENCPoolMethod::None,
		true);
	if (Comp != nullptr)
	{
		Comp->SetCastShadow(false);
		Comp->SetAffectDynamicIndirectLighting(false);
		Comp->SetAffectDistanceFieldLighting(false);
	}
	return Comp;
}

bool UAscensionVFXLibrary::ConfigureNiagaraSystemSpriteMaterial(
	UNiagaraSystem* System,
	UMaterialInterface* SpriteMaterial,
	bool bVelocityAligned)
{
#if WITH_EDITOR
	if (System == nullptr || SpriteMaterial == nullptr)
	{
		return false;
	}

	System->EnsureFullyLoaded();
	System->Modify();

	int32 UpdatedCount = 0;
	ForEachObjectWithOuter(System, [&](UObject* InnerObj)
	{
		if (UNiagaraSpriteRendererProperties* SpriteRenderer = Cast<UNiagaraSpriteRendererProperties>(InnerObj))
		{
			SpriteRenderer->Modify();
			SpriteRenderer->Material = SpriteMaterial;
			if (bVelocityAligned)
			{
				SpriteRenderer->Alignment = ENiagaraSpriteAlignment::VelocityAligned;
			}
			++UpdatedCount;
		}
	});

	if (UpdatedCount > 0)
	{
		System->RequestCompile(true);
		System->WaitForCompilationComplete(false, false);
		System->MarkPackageDirty();
		return true;
	}
#endif
	return false;
}
