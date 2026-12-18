#include "Player/FirstPersonKatanaComponent.h"
#include "Audio/KineticAudioSubsystem.h"
#include "Player/KineticCharacter.h"
#include "Player/KineticMovementComponent.h"
#include "Cards/CardInventoryComponent.h"
#include "Cards/ProjectileActor.h"
#include "Core/KineticVisuals.h"
#include "Core/KineticTrace.h"
#include "Core/KineticTimeSubsystem.h"
#include "FX/KineticFX.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/App.h"
#include "Core/KineticCombat.h"
#include "Core/KineticTuning.h"
#include "Enemies/BaseEnemy.h"

namespace
{
	FQuat Q(float Pitch, float Yaw, float Roll)
	{
		return FRotator(Pitch, Yaw, Roll).Quaternion();
	}

	float EaseOutCubic(float T)
	{
		return 1.f - FMath::Pow(1.f - FMath::Clamp(T, 0.f, 1.f), 3.f);
	}

	constexpr int32 TrailCount = 28;
	constexpr float TrailLife = 0.14f;
}

UFirstPersonKatanaComponent::UFirstPersonKatanaComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	SetMobility(EComponentMobility::Movable);
}

AKineticCharacter* UFirstPersonKatanaComponent::GetKineticOwner() const
{
	return Cast<AKineticCharacter>(GetOwner());
}

float UFirstPersonKatanaComponent::GetSlashHalfAngle() const
{
	return FMath::Min(80.f, BaseHalfAngle * FMath::Lerp(1.f, RangeMultiplier, 0.6f));
}

void UFirstPersonKatanaComponent::BeginPlay()
{
	Super::BeginPlay();
	BuildMesh();
	CurrentPose = GetIdlePose();
	ApplyPose(CurrentPose);
}

void UFirstPersonKatanaComponent::BuildMesh()
{
	AActor* Owner = GetOwner();
	if (!IsValid(Owner) || Parts.Num() > 0)
	{
		return;
	}
	UMaterialInstanceDynamic* Steel = KineticVisuals::MakeSurface(Owner, FLinearColor(0.055f, 0.064f, 0.078f), 0.32f, KineticPalette::BladeEdge, 0.03f, 9999.f);
	if (Steel)
	{
		Steel->SetScalarParameterValue(TEXT("Metallic"), 0.78f);
		Steel->SetScalarParameterValue(TEXT("SeamDarken"), 1.f);
	}
	UMaterialInstanceDynamic* Wrap = KineticVisuals::MakeSurface(Owner, FLinearColor(0.014f, 0.015f, 0.018f), 0.76f, FLinearColor::Black, 0.f, 9999.f);
	if (Wrap)
	{
		Wrap->SetScalarParameterValue(TEXT("Metallic"), 0.08f);
		Wrap->SetScalarParameterValue(TEXT("SeamDarken"), 1.f);
	}
	EdgeMID = KineticVisuals::MakeGlow(Owner, KineticPalette::BladeEdge, 3.5f);

	// Prefer the custom Brutalist-Cyber katana asset (/Game/Meshes/SM_KineticKatana); fall back to procedural primitives if missing.
	if (UStaticMesh* KatanaMesh = KineticVisuals::GetKatanaMesh())
	{
		// Mesh has grip center at (0,0,0), guard at Z=+13cm, blade along +Z to +92cm, cutting edge on +Y.
		// Offset Z=-12cm so the guard aligns with component Z=+1cm and tip aligns with BladeLength+4cm for poses & trails.
		if (UStaticMeshComponent* KatanaComp = KineticVisuals::AddStaticMesh(Owner, this, KatanaMesh,
			FVector(0.f, 0.f, -12.f), FVector::OneVector, FRotator::ZeroRotator, false, false))
		{
			KatanaComp->SetMaterial(0, Steel);   // M_Katana_Body: dark matte brutalist metal
			KatanaComp->SetMaterial(1, Wrap);    // M_Katana_Grip: ribbed tactical handle
			KatanaComp->SetMaterial(2, EdgeMID); // M_Katana_Edge: glowing cyan blade edge & cyber accents
			KatanaComp->SetOnlyOwnerSee(true);
			KatanaComp->bCastDynamicShadow = false;
			KatanaComp->SetCastShadow(false);
			Parts.Add(KatanaComp);
		}
		// Segmented cyber right hand gripping the katana tsuka handle directly near the upper grip.
		if (UStaticMesh* RightHandAsset = KineticVisuals::GetAssetMesh(TEXT("SM_CyberHand_Right")))
		{
			if (UStaticMeshComponent* RightHandComp = KineticVisuals::AddStaticMesh(Owner, this, RightHandAsset,
				FVector(0.f, 0.f, -9.5f), FVector(1.06f), FRotator(0.f, -18.f, -16.f), false, false))
			{
				FCyberMaterialOverrides Ov;
				Ov.DarkMetal = Steel;
				Ov.Rubber = Wrap;
				Ov.EmissiveDefault = EdgeMID;
				KineticVisuals::ApplyCyberMaterials(RightHandComp, Owner, Ov);
				RightHandComp->SetOnlyOwnerSee(true);
				RightHandComp->bCastDynamicShadow = false;
				RightHandComp->SetCastShadow(false);
				Parts.Add(RightHandComp);
			}
		}
	}
	else
	{
		UMaterialInstanceDynamic* Guard = KineticVisuals::MakeSurface(Owner, FLinearColor(0.03f, 0.03f, 0.035f), 0.3f, KineticPalette::BladeEdge, 0.f, 9999.f);
		UMaterialInstanceDynamic* Accent = KineticVisuals::MakeGlow(Owner, KineticPalette::BladeEdge, 6.f);

		// Local space: blade along +Z from the guard. Engine cube = 100cm, cylinder = 100cm tall / 100cm wide.
		auto Add = [this, Owner](EKineticShape Shape, const FVector& Loc, const FVector& Scale, const FRotator& Rot, UMaterialInterface* Mat)
		{
			if (UStaticMeshComponent* C = KineticVisuals::AddPart(Owner, this, Shape, Loc, Scale, Rot, Mat, false, false))
			{
				C->SetOnlyOwnerSee(true);
				C->bCastDynamicShadow = false;
				C->SetCastShadow(false);
				Parts.Add(C);
			}
		};
		const float L = BladeLength;
		// Handle (tsuka) + pommel
		Add(EKineticShape::Cylinder, FVector(0, 0, -11.f), FVector(0.034f, 0.03f, 0.22f), FRotator::ZeroRotator, Wrap);
		Add(EKineticShape::Cylinder, FVector(0, 0, -22.5f), FVector(0.04f, 0.036f, 0.02f), FRotator::ZeroRotator, Guard);
		// Wrap bands (cyan micro accents)
		Add(EKineticShape::Cylinder, FVector(0, 0, -6.f), FVector(0.037f, 0.033f, 0.006f), FRotator::ZeroRotator, Accent);
		Add(EKineticShape::Cylinder, FVector(0, 0, -16.f), FVector(0.037f, 0.033f, 0.006f), FRotator::ZeroRotator, Accent);
		// Guard (tsuba): flat rectangular brutalist plate
		Add(EKineticShape::Cube, FVector(0, 0, 0.8f), FVector(0.075f, 0.055f, 0.016f), FRotator::ZeroRotator, Guard);
		// Blade body
		Add(EKineticShape::Cube, FVector(0, 0.2f, L * 0.5f + 1.5f), FVector(0.007f, 0.03f, L / 100.f), FRotator::ZeroRotator, Steel);
		// Cutting edge (glowing)
		Add(EKineticShape::Cube, FVector(0, 1.75f, L * 0.5f + 1.5f), FVector(0.004f, 0.004f, L / 100.f), FRotator::ZeroRotator, EdgeMID);
		// Tip (angled kissaki)
		Add(EKineticShape::Cube, FVector(0, 0.9f, L + 3.4f), FVector(0.0068f, 0.022f, 0.06f), FRotator(0.f, 0.f, -32.f), Steel);
		Add(EKineticShape::Cube, FVector(0, 2.1f, L + 2.6f), FVector(0.004f, 0.004f, 0.05f), FRotator(0.f, 0.f, -32.f), EdgeMID);
	}

	// Trail pool + tactical left cyber hand & holographic 3D Soul Card display attached to the camera.
	USceneComponent* CameraParent = GetAttachParent();
	if (CameraParent)
	{
		if (UStaticMesh* LeftHandAsset = KineticVisuals::GetAssetMesh(TEXT("SM_CyberHand_Left")))
		{
			LeftHandRoot = NewObject<USceneComponent>(Owner, TEXT("LeftHandRoot"));
			LeftHandRoot->SetupAttachment(CameraParent);
			LeftHandRoot->SetMobility(EComponentMobility::Movable);
			LeftHandRoot->SetRelativeLocation(FVector(35.f, -24.f, -18.5f));
			LeftHandRoot->RegisterComponent();
			Owner->AddInstanceComponent(LeftHandRoot);

			// Orient left hand so forearm (+Y) runs back-left-down to shoulder and thumb (+Z) points up-inward.
			const FVector ForearmDir = FVector(-0.78f, -0.42f, -0.46f).GetSafeNormal();
			const FVector ThumbUp = FVector(0.15f, 0.35f, 0.92f).GetSafeNormal();
			const FRotator LeftHandRot = FRotationMatrix::MakeFromYZ(ForearmDir, ThumbUp).Rotator();

			LeftHandMesh = KineticVisuals::AddStaticMesh(Owner, LeftHandRoot, LeftHandAsset,
				FVector::ZeroVector, FVector(1.02f), LeftHandRot, false, false);
			if (LeftHandMesh)
			{
				FCyberMaterialOverrides Ov;
				Ov.DarkMetal = Steel;
				Ov.Rubber = Wrap;
				Ov.EmissiveDefault = EdgeMID;
				KineticVisuals::ApplyCyberMaterials(LeftHandMesh, Owner, Ov);
				LeftHandMesh->SetOnlyOwnerSee(true);
				LeftHandMesh->bCastDynamicShadow = false;
				LeftHandMesh->SetCastShadow(false);
			}

			// Holographic 3D Soul Card hovering above the left cyber palm when a card is held.
			if (UStaticMesh* CardAsset = KineticVisuals::GetAssetMesh(TEXT("SM_SoulCard_3D")))
			{
				HeldCardMID = KineticVisuals::MakeGlow(Owner, KineticPalette::Kunai, 7.f);
				HeldCardMesh = KineticVisuals::AddStaticMesh(Owner, LeftHandRoot, CardAsset,
					FVector(3.f, 5.f, 11.f), FVector(0.68f), FRotator(8.f, 65.f, -12.f), false, false);
				if (HeldCardMesh)
				{
					FCyberMaterialOverrides Ov;
					Ov.EmissiveDefault = HeldCardMID;
					KineticVisuals::ApplyCyberMaterials(HeldCardMesh, Owner, Ov);
					HeldCardMesh->SetOnlyOwnerSee(true);
					HeldCardMesh->bCastDynamicShadow = false;
					HeldCardMesh->SetCastShadow(false);
					HeldCardMesh->SetVisibility(false);
				}
			}

			// Real ability objects per Soul Card (falls back to the held card when a mesh is not imported).
			static const TCHAR* AbilityNames[] = { nullptr, TEXT("SM_Ability_Kunai"), TEXT("SM_Ability_Scatter"), TEXT("SM_Ability_Surge"),
				TEXT("SM_Ability_Tether"), TEXT("SM_Ability_Prism"), TEXT("SM_Ability_Vortex") };
			AbilityMeshes.SetNum(UE_ARRAY_COUNT(AbilityNames));
			AbilityBaseScale.Init(1.f, UE_ARRAY_COUNT(AbilityNames));
			for (int32 t = 1; t < static_cast<int32>(UE_ARRAY_COUNT(AbilityNames)); ++t)
			{
				UStaticMesh* AbilityAsset = KineticVisuals::GetAssetMesh(AbilityNames[t]);
				if (!AbilityAsset && t == static_cast<int32>(ECardType::Kunai))
				{
					AbilityAsset = KineticVisuals::GetAssetMesh(TEXT("SM_Projectile_Kunai"));
				}
				if (!AbilityAsset)
				{
					continue;
				}
				// Normalise every mesh to the same in-hand size, whatever scale it was authored at.
				const float Radius = FMath::Max(AbilityAsset->GetBounds().SphereRadius, 1.f);
				AbilityBaseScale[t] = KineticTuning::AbilityHeldSize / Radius;
				UStaticMeshComponent* Comp = KineticVisuals::AddStaticMesh(Owner, LeftHandRoot, AbilityAsset,
					FVector(4.f, 4.f, 8.f), FVector(AbilityBaseScale[t]), FRotator::ZeroRotator, false, false);
				if (Comp)
				{
					FCyberMaterialOverrides Ov;
					Ov.DarkMetal = KineticVisuals::GetPBRMaterial(EKineticPBR::CarbonMetal);
					if (!Ov.DarkMetal)
					{
						Ov.DarkMetal = Steel;
					}
					Ov.Rubber = Wrap;
					Ov.EmissiveDefault = HeldCardMID;
					KineticVisuals::ApplyCyberMaterials(Comp, Owner, Ov);
					Comp->SetOnlyOwnerSee(true);
					Comp->bCastDynamicShadow = false;
					Comp->SetCastShadow(false);
					Comp->SetVisibility(false);
				}
				AbilityMeshes[t] = Comp;
			}
		}
	}
	for (int32 i = 0; i < TrailCount; ++i)
	{
		UMaterialInstanceDynamic* MID = KineticVisuals::MakeVFXMask(Owner, TEXT("/Game/VFX/Textures/T_VFX_KatanaSlash_Arc.T_VFX_KatanaSlash_Arc"),
			KineticPalette::BladeEdge, 3.2f, 0.f);
		UStaticMeshComponent* C = KineticVisuals::AddPart(Owner, CameraParent ? CameraParent : this, EKineticShape::Plane,
			FVector::ZeroVector, FVector(0.01f), FRotator::ZeroRotator, MID, false, false);
		if (C)
		{
			C->SetVisibility(false);
			C->SetOnlyOwnerSee(true);
			TrailPool.Add(C);
			TrailMIDs.Add(MID);
			TrailAge.Add(-1.f);
		}
	}
}

UFirstPersonKatanaComponent::FPose UFirstPersonKatanaComponent::GetIdlePose() const
{
	return FPose{ FVector(34.f, 29.f, -30.f), Q(-50.f, 0.f, 8.f) };
}

UFirstPersonKatanaComponent::FPose UFirstPersonKatanaComponent::MirrorPose(const FPose& P) const
{
	const FRotator R = P.Rot.Rotator();
	return FPose{ FVector(P.Loc.X, -P.Loc.Y, P.Loc.Z), FRotator(R.Pitch, -R.Yaw, -R.Roll).Quaternion() };
}

void UFirstPersonKatanaComponent::ApplyPose(const FPose& P)
{
	SetRelativeLocationAndRotation(P.Loc, P.Rot);
}

bool UFirstPersonKatanaComponent::TrySlash()
{
	const UWorld* World = GetWorld();
	if (!World || !bArmed)
	{
		return false;
	}
	const float Now = World->GetTimeSeconds();
	if (Now - LastSlashWorldTime < Cooldown)
	{
		return false;
	}
	ForceSlash();
	return true;
}

void UFirstPersonKatanaComponent::ForceSlash()
{
	const UWorld* World = GetWorld();
	if (!World || !bArmed)
	{
		return;
	}
	LastSlashWorldTime = World->GetTimeSeconds();
	SlashTime = 0.f;
	RecoverTime = -1.f;
	bMirror = !bMirror;
	bHitsResolved = false;
	bHasPrevTip = false;
	EdgeGlow = 1.f;
	if (AKineticCharacter* Char = GetKineticOwner())
	{
		Char->AddTrauma(0.08f);
	}
	UKineticAudioSubsystem::Play2D(this, EKineticSFX::Slash);
	ResolveSlashHits();
	ResolveDeflects(true);
}

bool UFirstPersonKatanaComponent::IsDeflectWindowOpen() const
{
	return SlashTime >= 0.f && SlashTime <= DeflectWindow * DeflectWindowMultiplier;
}

void UFirstPersonKatanaComponent::PlayFlourish(const FLinearColor& Color)
{
	FlourishTime = 0.f;
	KineticVisuals::SetColor(EdgeMID, Color);
	EdgeGlow = 1.f;
}

void UFirstPersonKatanaComponent::ResetState()
{
	SlashTime = -1.f;
	RecoverTime = -1.f;
	FlourishTime = -1.f;
	LastSlashWorldTime = -10.f;
	bHasPrevTip = false;
	for (int32 i = 0; i < TrailPool.Num(); ++i)
	{
		TrailAge[i] = -1.f;
		if (IsValid(TrailPool[i]))
		{
			TrailPool[i]->SetVisibility(false);
		}
	}
	CurrentPose = GetIdlePose();
	ApplyPose(CurrentPose);
}

FVector UFirstPersonKatanaComponent::GetAimPoint() const
{
	const AKineticCharacter* Char = GetKineticOwner();
	if (!Char)
	{
		return FVector::ZeroVector;
	}
	const FVector Start = Char->GetViewLocation();
	const FVector End = Start + Char->GetViewDirection() * 8000.f;
	FVector Hit;
	KineticTrace::ClearDistance(GetWorld(), Start, End, &Hit);
	return Hit;
}

AActor* UFirstPersonKatanaComponent::FindHomingTarget(const FVector& From) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	const FVector Aim = GetAimPoint();
	AActor* Best = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* A = *It;
		if (!IsValid(A) || !A->ActorHasTag(TEXT("KineticEnemy")))
		{
			continue;
		}
		const float D = FVector::DistSquared(A->GetActorLocation(), Aim) * 0.5f + FVector::DistSquared(A->GetActorLocation(), From);
		if (D < BestDist && !KineticTrace::IsBlocked(World, From, A->GetActorLocation(), A))
		{
			BestDist = D;
			Best = A;
		}
	}
	return Best;
}

int32 UFirstPersonKatanaComponent::ResolveDeflects(bool bPressFrame)
{
	UWorld* World = GetWorld();
	AKineticCharacter* Char = GetKineticOwner();
	if (!World || !Char || !bArmed)
	{
		return 0;
	}
	const FVector View = Char->GetViewLocation();
	const FVector Dir = Char->GetViewDirection();
	const FVector Body = Char->GetActorLocation();
	int32 Count = 0;
	bool bPerfect = false;
	FVector PerfectLocation = FVector::ZeroVector;
	for (TActorIterator<AKineticProjectile> It(World); It; ++It)
	{
		AKineticProjectile* P = *It;
		if (!IsValid(P) || !P->IsHostile())
		{
			continue;
		}
		const FVector To = P->GetActorLocation() - View;
		const float Dist = To.Size();
		if (Dist > DeflectRadius * FMath::Lerp(1.f, DeflectWindowMultiplier, 0.4f))
		{
			continue;
		}
		if (Dist > 60.f && FVector::DotProduct(To / Dist, Dir) < 0.1f)
		{
			continue;
		}
		// Perfect deflect: the shot was about to connect (time-to-impact inside the perfect window).
		const float ShotSpeed = FMath::Max(P->GetShotVelocity().Size(), 1.f);
		const float TimeToImpact = FMath::Max(0.f, FVector::Dist(P->GetActorLocation(), Body) - 60.f) / ShotSpeed;
		ABaseEnemy* Shooter = Cast<ABaseEnemy>(P->GetShooter());
		const FVector ToBody = (Body - P->GetActorLocation()).GetSafeNormal();
		const bool bIsPerfect = bPressFrame && TimeToImpact <= KineticTuning::PerfectDeflectWindow * PerfectWindowMultiplier
			&& FVector::DotProduct(P->GetShotVelocity().GetSafeNormal(), ToBody) > 0.8f
			&& IsValid(Shooter) && !Shooter->IsDead();
		if (bIsPerfect)
		{
			const FVector NewDir = (Shooter->GetAimPoint() - P->GetActorLocation()).GetSafeNormal();
			P->Deflect(NewDir.IsNearlyZero() ? Dir : NewDir, DeflectSpeedMultiplier / 1.5f * KineticTuning::PerfectDeflectSpeedMultiplier, Shooter);
			AKineticFX::SpawnSpark(World, P->GetActorLocation(), FLinearColor(1.f, 0.95f, 0.75f), 2.6f);
			AKineticFX::SpawnRing(World, P->GetActorLocation(), FLinearColor(1.f, 0.95f, 0.75f), 140.f, 0.22f);
			bPerfect = true;
			PerfectLocation = P->GetActorLocation();
			++Count;
			continue;
		}
		AActor* Homing = bHomingDeflect ? FindHomingTarget(P->GetActorLocation()) : nullptr;
		FVector NewDir = (GetAimPoint() - P->GetActorLocation()).GetSafeNormal();
		if (NewDir.IsNearlyZero())
		{
			NewDir = Dir;
		}
		P->Deflect(NewDir, DeflectSpeedMultiplier, Homing);
		AKineticFX::SpawnSpark(World, P->GetActorLocation(), KineticPalette::BladeEdge, 1.4f);
		++Count;
	}
	if (Count > 0)
	{
		if (UKineticTimeSubsystem* Time = UKineticTimeSubsystem::Get(this))
		{
			if (bPerfect)
			{
				Time->Hitstop(KineticTuning::PerfectHitstopDuration, KineticTuning::PerfectHitstopScale);
			}
			else
			{
				Time->Hitstop(0.04f, 0.05f);
			}
		}
		Char->AddTrauma(bPerfect ? 0.45f : 0.32f);
		Char->AddFOVKick(bPerfect ? 6.f : 3.f);
		EdgeGlow = bPerfect ? 3.f : 1.6f;
		if (bPerfect)
		{
			Char->NotifyPerfectDeflect(PerfectLocation);
			UKineticAudioSubsystem::Play2D(this, EKineticSFX::PerfectDeflect);
		}
		else
		{
			UKineticAudioSubsystem::Play2D(this, EKineticSFX::Deflect);
		}
	}
	return Count;
}

bool UFirstPersonKatanaComponent::IsDeflectableShotNear() const
{
	const UWorld* World = GetWorld();
	const AKineticCharacter* Char = GetKineticOwner();
	if (!World || !Char || !bArmed)
	{
		return false;
	}
	const FVector View = Char->GetViewLocation();
	const FVector Dir = Char->GetViewDirection();
	for (TActorIterator<AKineticProjectile> It(World); It; ++It)
	{
		const AKineticProjectile* P = *It;
		if (!IsValid(P) || !P->IsHostile())
		{
			continue;
		}
		const FVector To = P->GetActorLocation() - View;
		const float Dist = To.Size();
		if (Dist < DeflectRadius * 1.6f && (Dist < 60.f || FVector::DotProduct(To / Dist, Dir) > 0.1f))
		{
			return true;
		}
	}
	return false;
}

void UFirstPersonKatanaComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const float RealDelta = FMath::Min(static_cast<float>(FApp::GetDeltaTime()), 0.1f);

	if (SlashTime >= 0.f)
	{
		SlashTime += DeltaTime;
		if (IsDeflectWindowOpen())
		{
			ResolveDeflects();
		}
		if (SlashTime >= SlashDuration)
		{
			SlashTime = -1.f;
			RecoverTime = 0.f;
			RecoverFrom = CurrentPose;
			bHasPrevTip = false;
		}
	}
	UpdateAnimation(RealDelta, DeltaTime);
	UpdateTrail(DeltaTime);
}

void UFirstPersonKatanaComponent::UpdateAnimation(float RealDelta, float GameDelta)
{
	const AKineticCharacter* Char = GetKineticOwner();
	FPose Idle = GetIdlePose();

	// Look lag sway + run bob.
	if (Char)
	{
		const AController* C = Char->GetController();
		const FRotator Rot = C ? C->GetControlRotation() : FRotator::ZeroRotator;
		const float DYaw = FMath::Clamp(FRotator::NormalizeAxis(Rot.Yaw - LastControlRot.Yaw), -12.f, 12.f);
		const float DPitch = FMath::Clamp(FRotator::NormalizeAxis(Rot.Pitch - LastControlRot.Pitch), -12.f, 12.f);
		LastControlRot = Rot;
		LookLag = FMath::Vector2DInterpTo(LookLag, FVector2D(-DYaw, DPitch) * 0.9f, RealDelta, 10.f);
		const float Speed = Char->GetHorizontalSpeed();
		const bool bGrounded = Char->GetKineticMovement() && Char->GetKineticMovement()->IsMovingOnGround();
		if (bGrounded)
		{
			SwayPhase += GameDelta * Speed * 0.0105f;
		}
		const float Amp = bGrounded ? FMath::Clamp(Speed / 1100.f, 0.f, 1.2f) : 0.15f;
		Idle.Loc += FVector(0.f, FMath::Cos(SwayPhase) * 1.4f * Amp + LookLag.X * 0.6f, FMath::Abs(FMath::Sin(SwayPhase)) * -1.6f * Amp - LookLag.Y * 0.5f);
		Idle.Rot = Idle.Rot * Q(LookLag.Y * 0.6f, LookLag.X * 0.8f, 0.f);
		// Lower the blade a bit while falling fast / sliding.
		if (Char->GetKineticMovement() && Char->GetKineticMovement()->IsSliding())
		{
			Idle.Loc += FVector(4.f, 3.f, 4.f);
			Idle.Rot = Idle.Rot * Q(-10.f, 0.f, 10.f);
		}
	}

	if (FlourishTime >= 0.f)
	{
		FlourishTime += GameDelta;
		const float F = FMath::Sin(FMath::Clamp(FlourishTime / 0.25f, 0.f, 1.f) * PI);
		Idle.Loc += FVector(6.f * F, -4.f * F, 5.f * F);
		Idle.Rot = Idle.Rot * Q(10.f * F, 0.f, -25.f * F);
		if (FlourishTime > 0.25f)
		{
			FlourishTime = -1.f;
			KineticVisuals::SetColor(EdgeMID, KineticPalette::BladeEdge);
		}
	}

	if (SlashTime >= 0.f)
	{
		FPose Wind{ FVector(24.f, 40.f, -6.f), Q(-8.f, 14.f, 72.f) };
		FPose Mid{ FVector(48.f, 6.f, -16.f), Q(-84.f, 0.f, 8.f) };
		FPose End{ FVector(40.f, -30.f, -38.f), Q(-118.f, -18.f, -55.f) };
		if (bMirror)
		{
			Wind = MirrorPose(Wind);
			Mid = MirrorPose(Mid);
			End = MirrorPose(End);
		}
		const float T = SlashTime / SlashDuration;
		FPose P;
		if (T < 0.15f)
		{
			const float A = EaseOutCubic(T / 0.15f);
			P.Loc = FMath::Lerp(Idle.Loc, Wind.Loc, A);
			P.Rot = FQuat::Slerp(Idle.Rot, Wind.Rot, A);
		}
		else if (T < 0.38f)
		{
			const float A = (T - 0.15f) / 0.23f;
			P.Loc = FMath::Lerp(Wind.Loc, Mid.Loc, A);
			P.Rot = FQuat::Slerp(Wind.Rot, Mid.Rot, A);
		}
		else if (T < 0.6f)
		{
			const float A = EaseOutCubic((T - 0.38f) / 0.22f);
			P.Loc = FMath::Lerp(Mid.Loc, End.Loc, A);
			P.Rot = FQuat::Slerp(Mid.Rot, End.Rot, A);
		}
		else
		{
			P = End;
		}
		CurrentPose = P;
	}
	else if (RecoverTime >= 0.f)
	{
		RecoverTime += GameDelta;
		const float A = EaseOutCubic(RecoverTime / RecoverDuration);
		CurrentPose.Loc = FMath::Lerp(RecoverFrom.Loc, Idle.Loc, A);
		CurrentPose.Rot = FQuat::Slerp(RecoverFrom.Rot, Idle.Rot, A);
		if (RecoverTime >= RecoverDuration)
		{
			RecoverTime = -1.f;
		}
	}
	else
	{
		const float A = FMath::Clamp(RealDelta * 18.f, 0.f, 1.f);
		CurrentPose.Loc = FMath::Lerp(CurrentPose.Loc, Idle.Loc, A);
		CurrentPose.Rot = FQuat::Slerp(CurrentPose.Rot, Idle.Rot, A);
	}
	ApplyPose(CurrentPose);

	EdgeGlow = FMath::FInterpTo(EdgeGlow, 0.f, RealDelta, 6.f);
	KineticVisuals::SetStrength(EdgeMID, 3.f + EdgeGlow * 14.f);

	// Animate tactical left cyber hand + active 3D Soul Card display in sync with sway, unarmed state and card flourish.
	if (IsValid(LeftHandRoot))
	{
		const bool bOwnerVisible = Char && !Char->IsHidden();
		if (IsValid(LeftHandMesh))
		{
			LeftHandMesh->SetVisibility(bOwnerVisible);
		}
		const float BobX = FMath::Cos(SwayPhase) * 0.9f;
		const float BobZ = FMath::Abs(FMath::Sin(SwayPhase)) * -1.1f;
		const float FlourishKick = (FlourishTime >= 0.f) ? FMath::Sin(FMath::Clamp(FlourishTime / 0.25f, 0.f, 1.f) * PI) : 0.f;
		const float UnarmedRaise = bArmed ? 0.f : 1.f;
		const FVector TargetLoc(
			35.f + FlourishKick * 8.f + UnarmedRaise * 4.f,
			-24.f + BobX + LookLag.X * 0.45f + FlourishKick * 5.f + UnarmedRaise * 4.f,
			-18.5f + BobZ - LookLag.Y * 0.4f + FlourishKick * 4.5f + UnarmedRaise * 3.5f);
		const FRotator TargetRot(LookLag.Y * 0.45f + FlourishKick * 14.f, LookLag.X * 0.6f + FlourishKick * 10.f, 0.f);
		LeftHandRoot->SetRelativeLocation(FMath::VInterpTo(LeftHandRoot->GetRelativeLocation(), TargetLoc, RealDelta, 16.f));
		LeftHandRoot->SetRelativeRotation(FMath::RInterpTo(LeftHandRoot->GetRelativeRotation(), TargetRot, RealDelta, 16.f));

		bool bAbilityShown = false;
		{
			const UCardInventoryComponent* Inv = Char ? Char->GetCards() : nullptr;
			const ECardType Active = Inv ? Inv->GetActiveCard() : ECardType::None;
			const int32 Idx = static_cast<int32>(Active);
			UStaticMeshComponent* Ability = AbilityMeshes.IsValidIndex(Idx) ? AbilityMeshes[Idx].Get() : nullptr;
			const float WorldTime = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;
			for (int32 t = 0; t < AbilityMeshes.Num(); ++t)
			{
				if (IsValid(AbilityMeshes[t]))
				{
					AbilityMeshes[t]->SetVisibility(bOwnerVisible && t == Idx && Active != ECardType::None);
				}
			}
			if (IsValid(Ability) && bOwnerVisible && Active != ECardType::None)
			{
				KineticVisuals::SetColor(HeldCardMID, KineticPalette::CardColor(Active));
				KineticVisuals::SetStrength(HeldCardMID, 6.f + 2.5f * FMath::Sin(WorldTime * 5.f) + FlourishKick * 12.f);
				const bool bGripped = Active == ECardType::Kunai || Active == ECardType::Scatter || Active == ECardType::Surge || Active == ECardType::Tether;
				const float Kick = FlourishKick * KineticTuning::AbilityKickDistance;
				const float S = AbilityBaseScale.IsValidIndex(Idx) ? AbilityBaseScale[Idx] : 1.f;
				if (bGripped)
				{
					// Held directly in the left cyber hand grip, aimed forward along the crosshair and thrust forward on F / RMB.
					const FVector GripOffset = (Active == ECardType::Surge)
						? FVector(1.5f + Kick, 0.5f, 0.8f)
						: FVector(2.5f + Kick, 1.2f, 2.0f + 0.35f * FMath::Sin(WorldTime * 2.f));
					const float GripScale = (Active == ECardType::Kunai) ? S * 1.12f : S;
					const FQuat AlignFwd(FVector::UpVector, FMath::DegreesToRadians(KineticTuning::AbilityGripYaw));
					const FQuat PitchTilt = FRotator(6.f - FlourishKick * 28.f, 0.f, 0.f).Quaternion();
					Ability->SetRelativeLocation(GripOffset);
					Ability->SetRelativeRotation((PitchTilt * AlignFwd).Rotator());
					Ability->SetRelativeScale3D(FVector(GripScale));
				}
				else
				{
					// Energy object hovering and turning above the visible open palm, clear of the bottom-left speedometer.
					Ability->SetRelativeLocation(FVector(4.f + Kick, 5.5f, KineticTuning::AbilityHoverHeight + 1.2f * FMath::Sin(WorldTime * 3.f)));
					Ability->SetRelativeRotation(FRotator(10.f * FMath::Sin(WorldTime * 1.3f), WorldTime * KineticTuning::AbilitySpinDegPerSec, 0.f));
					Ability->SetRelativeScale3D(FVector(S * KineticTuning::AbilityHoverScale * (1.f + 0.25f * FlourishKick)));
				}
			}
			if (IsValid(HeldCardMesh) && IsValid(Ability))
			{
				HeldCardMesh->SetVisibility(false); // the ability object replaces the generic card
				bAbilityShown = true;
			}
		}
		if (IsValid(HeldCardMesh) && !bAbilityShown)
		{
			const UCardInventoryComponent* Inv = Char ? Char->GetCards() : nullptr;
			const ECardType Active = Inv ? Inv->GetActiveCard() : ECardType::None;
			const bool bShowCard = bOwnerVisible && (Active != ECardType::None);
			HeldCardMesh->SetVisibility(bShowCard);
			if (bShowCard)
			{
				const float WorldTime = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;
				KineticVisuals::SetColor(HeldCardMID, KineticPalette::CardColor(Active));
				KineticVisuals::SetStrength(HeldCardMID, 6.f + 2.5f * FMath::Sin(WorldTime * 5.f) + FlourishKick * 12.f);
				HeldCardMesh->SetRelativeLocation(FVector(3.f, 5.f, 11.f + 1.2f * FMath::Sin(WorldTime * 3.f)));
				HeldCardMesh->SetRelativeRotation(FRotator(8.f, 65.f + 18.f * FMath::Sin(WorldTime * 1.8f), -12.f));
			}
		}
	}
}

void UFirstPersonKatanaComponent::UpdateTrail(float GameDelta)
{
	// Age & fade existing segments.
	for (int32 i = 0; i < TrailPool.Num(); ++i)
	{
		if (TrailAge[i] < 0.f)
		{
			continue;
		}
		TrailAge[i] += GameDelta;
		const float A = 1.f - TrailAge[i] / TrailLife;
		if (A <= 0.f)
		{
			TrailAge[i] = -1.f;
			if (IsValid(TrailPool[i]))
			{
				TrailPool[i]->SetVisibility(false);
			}
			continue;
		}
		KineticVisuals::SetOpacity(TrailMIDs[i], A * A * 0.3f);
	}

	if (SlashTime < 0.f)
	{
		return;
	}
	const float T = SlashTime / SlashDuration;
	if (T < 0.12f || T > 0.66f)
	{
		return;
	}
	const FVector Tip = CurrentPose.Loc + CurrentPose.Rot.RotateVector(FVector(0.f, 0.f, BladeLength + 4.f));
	const FVector MidP = CurrentPose.Loc + CurrentPose.Rot.RotateVector(FVector(0.f, 0.f, BladeLength * 0.62f));
	if (bHasPrevTip)
	{
		EmitTrailSegment(PrevTip, PrevMid, Tip, MidP);
	}
	PrevTip = Tip;
	PrevMid = MidP;
	bHasPrevTip = true;
}

void UFirstPersonKatanaComponent::EmitTrailSegment(const FVector& InPrevTip, const FVector& InPrevMid, const FVector& Tip, const FVector& MidP)
{
	if (TrailPool.Num() == 0)
	{
		return;
	}
	// A thin slab spanning the swept quad (prev tip/mid -> current tip/mid), in camera-local space.
	const FVector Center = (InPrevTip + InPrevMid + Tip + MidP) * 0.25f;
	const FVector Sweep = ((Tip + MidP) - (InPrevTip + InPrevMid)) * 0.5f;
	const FVector Span = ((Tip - MidP) + (InPrevTip - InPrevMid)) * 0.5f;
	const float SweepLen = Sweep.Size();
	const float SpanLen = Span.Size();
	if (SweepLen < 0.5f || SpanLen < 1.f)
	{
		return;
	}
	// Engine Plane lies in XY (normal +Z): align local +X with Sweep, local +Y with Span.
	const FRotator Rot = FRotationMatrix::MakeFromXY(Sweep / SweepLen, Span / SpanLen).Rotator();
	const int32 Index = TrailCursor;
	TrailCursor = (TrailCursor + 1) % TrailPool.Num();
	UStaticMeshComponent* C = TrailPool[Index];
	if (!IsValid(C))
	{
		return;
	}
	C->SetRelativeLocationAndRotation(Center, Rot);
	C->SetRelativeScale3D(FVector((SweepLen + 6.f) / 100.f, (SpanLen + 4.f) / 100.f, 1.f));
	C->SetVisibility(true);
	TrailAge[Index] = 0.f;
	KineticVisuals::SetOpacity(TrailMIDs[Index], 0.55f);
}

bool UFirstPersonKatanaComponent::IsEnemyInRange() const
{
	const UWorld* World = GetWorld();
	const AKineticCharacter* Char = GetKineticOwner();
	if (!World || !Char || !bArmed)
	{
		return false;
	}
	const FVector View = Char->GetViewLocation();
	const FVector Dir = Char->GetViewDirection();
	const float Range = GetSlashRange() + 40.f;
	const float CosA = FMath::Cos(FMath::DegreesToRadians(GetSlashHalfAngle()));
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		const AActor* A = *It;
		if (!IsValid(A) || !A->ActorHasTag(TEXT("KineticEnemy")))
		{
			continue;
		}
		const FVector To = A->GetActorLocation() - View;
		const float Dist = To.Size();
		if (Dist < Range && (Dist < 80.f || FVector::DotProduct(To / Dist, Dir) > CosA))
		{
			return true;
		}
	}
	return false;
}

void UFirstPersonKatanaComponent::ResolveSlashHits()
{
	UWorld* World = GetWorld();
	AKineticCharacter* Char = GetKineticOwner();
	if (!World || !Char)
	{
		return;
	}
	bHitsResolved = true;
	FKineticHit Hit;
	Hit.Source = EKillSource::Katana;
	Hit.From = Char->GetViewLocation();
	Hit.bBreaksShields = bShieldBreaker;
	int32 Blocked = 0;
	const int32 Kills = KineticCombat::HitCone(World, Char->GetViewLocation(), Char->GetViewDirection(), GetSlashRange(), GetSlashHalfAngle(), Hit, true, &Blocked);
	if (Kills > 0)
	{
		EdgeGlow = 2.f;
	}
	if (Blocked > 0)
	{
		// Shield clang: strong shake, short hitstop, hitmarker flash, no kill.
		Char->NotifyHitFeedback();
		Char->AddTrauma(0.35f);
		if (UKineticTimeSubsystem* Time = UKineticTimeSubsystem::Get(this))
		{
			Time->Hitstop(0.05f, 0.05f);
		}
	}
	// If the melee slash grazed nearby concrete/walls, burn a glowing katana scar decal onto the surface.
	FHitResult WallHit;
	FCollisionQueryParams WallParams(SCENE_QUERY_STAT(KatanaSlashDecal), false);
	WallParams.AddIgnoredActor(Char);
	FCollisionObjectQueryParams WallObj;
	WallObj.AddObjectTypesToQuery(ECC_WorldStatic);
	if (World->LineTraceSingleByObjectType(WallHit, Char->GetViewLocation(), Char->GetViewLocation() + Char->GetViewDirection() * FMath::Min(GetSlashRange(), 240.f), WallObj, WallParams))
	{
		AKineticFX::SpawnDecal(World, WallHit.ImpactPoint, WallHit.ImpactNormal, FVector(28.f, 76.f, 76.f),
			TEXT("/Game/Textures/Decals/T_Decal_KatanaSlashMark_Color.T_Decal_KatanaSlashMark_Color"),
			TEXT("/Game/Textures/Decals/T_Decal_KatanaSlashMark_Emissive.T_Decal_KatanaSlashMark_Emissive"),
			7.f, 14.f, bMirror ? -24.f : 24.f);
	}
}

void UFirstPersonKatanaComponent::SetArmed(bool bInArmed)
{
	if (bArmed == bInArmed)
	{
		return;
	}
	bArmed = bInArmed;
	SlashTime = -1.f;
	RecoverTime = -1.f;
	bHasPrevTip = false;
	for (UStaticMeshComponent* P : Parts)
	{
		if (IsValid(P))
		{
			P->SetVisibility(bArmed);
		}
	}
	if (bArmed)
	{
		// Catch: snap back to idle with a bright flourish.
		CurrentPose = GetIdlePose();
		ApplyPose(CurrentPose);
		PlayFlourish(KineticPalette::BladeEdge);
		EdgeGlow = 2.f;
	}
}
