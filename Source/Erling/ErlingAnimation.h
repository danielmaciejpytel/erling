#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ErlingAnimation.generated.h"

// Every wardrobe piece evaluates this same clock, including its morph curves.
UCLASS(Transient)
class ERLING_API UErlingAnimInstance : public UAnimInstance
{
    GENERATED_BODY()
protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};

UCLASS()
class ERLING_API UErlingMovement : public UCharacterMovementComponent
{
    GENERATED_BODY()
public:
    FVector LastMoveInputDirection=FVector::ZeroVector;
    float TurnSkidRemaining=0.f;
    // Input acceleration a ball-recovery branch cleared earlier in this frame. Character
    // movement reuses Acceleration across the substeps of one frame, so without this a
    // later substep would see "no input" and brake; at low FPS that cut the sprint speed.
    FVector SuppressedInputAcceleration=FVector::ZeroVector;
    uint64 SuppressedInputFrame=0;
    void SuppressInputForThisFrame();
    virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
};
