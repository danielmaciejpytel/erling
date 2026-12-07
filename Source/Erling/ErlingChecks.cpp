#include "Football.h"
#include "ErlingAnimation.h"
#include "ErlingTuning.h"
#include "ErlingBall.h"
#include "ErlingProfile.h"
#include "ErlingInterface.h"
#include "ErlingShot.h"
#include "ErlingTestExit.h"
#include "ErlingStylizedGoal.h"
#include "EngineUtils.h"
#include "Components/BoxComponent.h"
#include "Animation/AnimSequence.h"
#include "Animation/MorphTarget.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "UnrealClient.h"
#include "SkeletalRenderPublic.h"
#include "Kismet/GameplayStatics.h"
#include "InputKeyEventArgs.h"

#if !UE_BUILD_SHIPPING
// Chaos is linked only outside Shipping (Erling.Build.cs); used to read the particle's CCD flag.
#include "PhysicsProxy/SingleParticlePhysicsProxy.h"
// Opt-in runtime regression checks (-ErlingTest_Latest). Never compiled into Shipping.
void AFootballController::RunChecks()
{
    const double Now=GetWorld()->GetTimeSeconds();
    if(FParse::Param(FCommandLine::Get(),TEXT("BunRubberOnly")))
    {
        static int32 Stage=0;
        static double StageStarted=0.0;
        static FQuat BunNeutral=FQuat::Identity,RubberNeutral=FQuat::Identity;
        static float MaxBunMotion=0.f,MaxRubberMotion=0.f;
        static ErlingTestRun::FState BunRubberRun;
        static bool BunRubberKitApplied=false;
        ErlingTestRun::Begin(BunRubberRun,TEXT("bun_rubber"),FPaths::ProjectSavedDir()/TEXT("bun_rubber_runtime_checks.txt"));
        if(ErlingTestRun::Watchdog(BunRubberRun,TEXT("ERLING_BUNRUBBER_CHECKS_COMPLETE"),Report))return;
        auto CheckMotion=[this](const TCHAR* Label,bool Passed)
        {
            const FString Line=FString::Printf(TEXT("%s: %s\n"),Label,Passed?TEXT("PASS"):TEXT("FAIL"));
            Report+=Line;UE_LOG(LogTemp,Display,TEXT("BUN_RUBBER_CHECK %s"),*Line);
        };
        auto Finish=[this]()
        {
            ErlingTestRun::Finish(BunRubberRun,TEXT("ERLING_BUNRUBBER_CHECKS_COMPLETE"),Report,Report.Contains(TEXT(": FAIL")));
        };
        // The test needs SK_bun/SK_rubber: select the Ponytail hairstyle explicitly instead of trusting the saved profile.
        if(!BunRubberKitApplied&&Avatar)
        {
            Selection={1,0,1,1,1};if(Saved)Saved->Appearance=Selection;
            Avatar->ApplyKit(Selection,Catalog);BunRubberKitApplied=true;return;
        }
        USkeletalMeshComponent* Bun=nullptr;
        USkeletalMeshComponent* Rubber=nullptr;
        if(Avatar)for(USkeletalMeshComponent* Piece:Avatar->Pieces)
        {
            if(!Piece||!Piece->GetSkeletalMeshAsset())continue;
            if(Piece->GetSkeletalMeshAsset()->GetFName()==TEXT("SK_bun"))Bun=Piece;
            if(Piece->GetSkeletalMeshAsset()->GetFName()==TEXT("SK_rubber"))Rubber=Piece;
        }
        if(!Avatar||!Bun||!Rubber)
        {
            CheckMotion(TEXT("bun_and_rubber_meshes_available"),false);Finish();return;
        }
        if(Stage==0)
        {
            ChangeScreen(EScreen::Game);
            MoveForward=0;MoveRight=0;Sprint=false;
            Avatar->ClearAction();Avatar->PhysicalJump=false;
            Avatar->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
            Avatar->GetCharacterMovement()->StopMovementImmediately();
            Avatar->SetActorLocation(FVector(-350,0,100));
            Avatar->SetActorRotation(FRotator::ZeroRotator);
            Avatar->SetAnimation(TEXT("Idle_Breathe"));
            StageStarted=Now;Stage=3;return;
        }
        if(Stage==3)
        {
            // The neutral pose is read only once the springs have settled from the menu demo run
            // and the hairstyle switch; reading it on the first game frame made the check flaky.
            Avatar->SetAnimation(TEXT("Idle_Breathe"));
            Avatar->GetCharacterMovement()->Velocity=FVector::ZeroVector;
            if(Now-StageStarted<1.0)return;
            Avatar->SetAnimation(TEXT("Run"));
            Avatar->GetCharacterMovement()->Velocity=FVector(600,0,0);
            const FTransform Head=Bun->GetSocketTransform(TEXT("head"),RTS_Component);
            BunNeutral=(Head.GetRotation().Inverse()*Bun->GetSocketTransform(TEXT("bun_swing"),RTS_Component).GetRotation()).GetNormalized();
            const FTransform BunTransform=Rubber->GetSocketTransform(TEXT("bun_swing"),RTS_Component);
            RubberNeutral=(BunTransform.GetRotation().Inverse()*Rubber->GetSocketTransform(TEXT("rubber_swing"),RTS_Component).GetRotation()).GetNormalized();
            CheckMotion(TEXT("bun_swing_bone_imported"),Bun->GetBoneIndex(TEXT("bun_swing"))!=INDEX_NONE);
            CheckMotion(TEXT("rubber_swing_bone_imported"),Rubber->GetBoneIndex(TEXT("rubber_swing"))!=INDEX_NONE);
            StageStarted=Now;Stage=1;return;
        }
        if(Stage==1)
        {
            Avatar->SetAnimation(TEXT("Run"));
            Avatar->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
            Avatar->GetCharacterMovement()->Velocity=FVector(600,0,0);
            const FQuat BunNow=(Bun->GetSocketTransform(TEXT("head"),RTS_Component).GetRotation().Inverse()*
                Bun->GetSocketTransform(TEXT("bun_swing"),RTS_Component).GetRotation()).GetNormalized();
            const FQuat BunParent=Rubber->GetSocketTransform(TEXT("bun_swing"),RTS_Component).GetRotation();
            const FQuat RubberNow=(BunParent.Inverse()*Rubber->GetSocketTransform(TEXT("rubber_swing"),RTS_Component).GetRotation()).GetNormalized();
            MaxBunMotion=FMath::Max(MaxBunMotion,FMath::RadiansToDegrees(BunNeutral.AngularDistance(BunNow)));
            MaxRubberMotion=FMath::Max(MaxRubberMotion,FMath::RadiansToDegrees(RubberNeutral.AngularDistance(RubberNow)));
            if(Now-StageStarted>=1.2)
            {
                CheckMotion(TEXT("bun_swings_during_run"),MaxBunMotion>.1f);
                CheckMotion(TEXT("rubber_swings_during_run"),MaxRubberMotion>.05f);
                StageStarted=Now;Stage=2;
            }
            return;
        }
        if(Stage==2)
        {
            Avatar->SetAnimation(TEXT("Idle_Breathe"));
            Avatar->GetCharacterMovement()->Velocity=FVector::ZeroVector;
            if(Now-StageStarted>=.9)
            {
                const FQuat BunNow=(Bun->GetSocketTransform(TEXT("head"),RTS_Component).GetRotation().Inverse()*
                    Bun->GetSocketTransform(TEXT("bun_swing"),RTS_Component).GetRotation()).GetNormalized();
                const FQuat BunParent=Rubber->GetSocketTransform(TEXT("bun_swing"),RTS_Component).GetRotation();
                const FQuat RubberNow=(BunParent.Inverse()*Rubber->GetSocketTransform(TEXT("rubber_swing"),RTS_Component).GetRotation()).GetNormalized();
                CheckMotion(TEXT("bun_settles_after_run"),FMath::RadiansToDegrees(BunNeutral.AngularDistance(BunNow))<.2f);
                CheckMotion(TEXT("rubber_settles_after_run"),FMath::RadiansToDegrees(RubberNeutral.AngularDistance(RubberNow))<.2f);
                UE_LOG(LogTemp,Display,TEXT("BUN_RUBBER_MOTION_PEAKS bun=%.3f rubber=%.3f"),MaxBunMotion,MaxRubberMotion);
                Finish();
            }
            return;
        }
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ShotsOnly")))
    {
        static int32 ShotStage=0;
        static double ShotCheckAt=0;
        static ErlingTestRun::FState ShotsRun;
        ErlingTestRun::Begin(ShotsRun,TEXT("shots"),FPaths::ProjectSavedDir()/TEXT("runtime_checks_Shots.txt"));
        if(ErlingTestRun::Watchdog(ShotsRun,TEXT("ERLING_SHOT_CHECKS_COMPLETE"),Report))return;
        if(ShotCheckAt==0){ShotCheckAt=Now+3;return;}
        if(Now<ShotCheckAt)return;
        auto* Mode=GetWorld()->GetAuthGameMode<AFootballMode>();
        if(!Avatar||!Mode||!Mode->Ball)return;
        auto CheckShot=[this](const FString& Name,bool Passed)
        {
            const FString Line=FString::Printf(TEXT("%s: %s\n"),*Name,Passed?TEXT("PASS"):TEXT("FAIL"));
            Report+=Line;UE_LOG(LogTemp,Display,TEXT("SHOT_CHECK %s"),*Line);
        };
        auto PrepareShot=[&]()
        {
            ChangeScreen(EScreen::Game);CancelPendingActions();Sprint=false;MoveForward=0;MoveRight=0;TestDigitalMoveIntent=false;
            Avatar->ClearAction();Avatar->PhysicalJump=false;Avatar->PreviewAnimation=false;Avatar->CancelBallTrap();
            Avatar->GetCharacterMovement()->SetMovementMode(MOVE_Walking);Avatar->GetCharacterMovement()->StopMovementImmediately();Avatar->SetActorLocation(FVector(-350,0,100));
            Avatar->SetActorRotation(FRotator::ZeroRotator);Avatar->SetAnimation(TEXT("Idle_Breathe"));
            KickCooldown=0;Mode->ResetBall();Mode->Referee->LastShot=-10;
            Mode->Ball->SetWorldLocation(FVector(-225,0,28),false,nullptr,ETeleportType::TeleportPhysics);
            Mode->Ball->SetPhysicsLinearVelocity(FVector::ZeroVector);Saved->Language=0;
        };
        if(ShotStage==0)
        {
            PrepareShot();
            CheckShot(TEXT("half_hold_retains_full_power"),FMath::IsNearlyEqual(ErlingShot::PowerFromHoldSeconds(.75f),1.5f));
            CheckShot(TEXT("long_hold_stays_at_full_power"),FMath::IsNearlyEqual(ErlingShot::PowerFromHoldSeconds(3.f),1.5f));
            CheckShot(TEXT("negative_hold_is_zero"),ErlingShot::PowerFromHoldSeconds(-1.f)==0.f);
            const float Powers[]={.34f,.35f,.82f,.84f,1.019f,1.022f,1.027f,1.5f};
            const EErlingShotKind Kinds[]={EErlingShotKind::Pass,EErlingShotKind::Power,EErlingShotKind::Power,EErlingShotKind::UnderBar,
                EErlingShotKind::UnderBar,EErlingShotKind::Power,EErlingShotKind::TooHigh,EErlingShotKind::TooHigh};
            for(int32 I=0;I<UE_ARRAY_COUNT(Powers);++I)
                CheckShot(FString::Printf(TEXT("shot_boundary_%d"),I),EvaluateShot(Powers[I],FVector::ForwardVector).Kind==Kinds[I]);
            for(int32 Sign:{-1,1})for(float X:{-1500.f,1200.f})for(float Side:{0.f,.25f})
            {
                Mode->Ball->SetWorldLocation(FVector(Sign*X,100,28),false,nullptr,ETeleportType::TeleportPhysics);
                const auto Shot=EvaluateShot(.96f,FVector(Sign,Side,0).GetSafeNormal());
                CheckShot(FString::Printf(TEXT("underbar_direction_%d_distance_%.0f_angle_%.2f"),Sign,X,Side),
                    Shot.bHasAim&&Shot.Kind==EErlingShotKind::UnderBar&&FMath::IsNearlyEqual(Shot.AimTarget.Z,212.8f,.2f)&&
                    FMath::IsNearlyEqual(Shot.AimTarget.X,Sign*ErlingPitch::GoalLineX,.1f)&&!Shot.Velocity.ContainsNaN());
            }
            const auto Sideways=EvaluateShot(.6f,FVector::RightVector);
            CheckShot(TEXT("sideways_shot_has_no_false_goal_prediction"),!Sideways.bHasAim&&Sideways.Kind==EErlingShotKind::Power&&!Sideways.Velocity.ContainsNaN());
        }
        else if(ShotStage<=6)
        {
            if(ShotStage==4)CheckShot(TEXT("underbar_flight_really_scores"),Mode->Referee->Scored);
            PrepareShot();
            const float Holds[]={.1f,.3f,.48f,.6f,.75f,1.5f};
            const float Powers[]={.2f,.6f,.96f,1.2f,1.5f,1.5f};
            const EErlingShotKind Kinds[]={EErlingShotKind::Pass,EErlingShotKind::Power,EErlingShotKind::UnderBar,
                EErlingShotKind::TooHigh,EErlingShotKind::TooHigh,EErlingShotKind::TooHigh};
            const int32 I=ShotStage-1;
            const FString Prefix=FString::Printf(TEXT("hold_%.2f_"),Holds[I]);
            StartCharge();ChargeStarted=Now-Holds[I];
            const auto Preview=EvaluateShot(GetShotChargePower(),ShotChargeAimDirection);
            CheckShot(Prefix+TEXT("charge_matches_preview"),Charging&&ShotChargeArmed&&FMath::IsNearlyEqual(GetShotChargePower(),Powers[I],.001f)&&Preview.Kind==Kinds[I]);
            const float Speeds[]={1390.f,2320.f,2752.f,2960.f,3200.f,3200.f};
            const float Heights[]={65.2f,148.f,212.8f,300.f,420.f,420.f};
            CheckShot(Prefix+TEXT("retains_original_ballistic_curve"),FMath::IsNearlyEqual(Preview.Velocity.Size2D(),Speeds[I],.2f)&&
                FMath::IsNearlyEqual(GetWorld()->GetGravityZ(),-980.f,.1f)&&FMath::IsNearlyEqual(Preview.AimTarget.Z,Heights[I],.2f));
            CheckShot(Prefix+TEXT("hud_available"),UI!=nullptr);if(UI)UI->RunUIChecks();
            if(UI&&(I==2||I==3)){Saved->Language=1;UI->RunUIChecks();Saved->Language=0;}
            ReleaseCharge();
            CheckShot(Prefix+TEXT("release_retains_preview_target"),PendingShot&&!Charging&&PendingAimTarget.Equals(Preview.AimTarget,.1f)&&PendingVelocity.Equals(Preview.Velocity,.1f));
            // Every shot, under-bar included, is a plain kick that has to reach the ball.
            CheckShot(Prefix+TEXT("animation_matches_preview"),Avatar->Action==AFootballPlayer::EAction::Kick&&(Avatar->CurrentAnimation==TEXT("Kick_Left")||Avatar->CurrentAnimation==TEXT("Kick_Right")));
            {
                const FName FootName=Avatar->CurrentAnimation==TEXT("Kick_Left")?TEXT("foot_l"):TEXT("foot_r");
                const FVector Foot=Avatar->GetMesh()->GetSocketLocation(FootName);
                Mode->Ball->SetWorldLocation(Foot+FVector(25,0,22),false,nullptr,ETeleportType::TeleportPhysics);
                Avatar->ActionElapsed=ShotContactTime;
            }
            UpdateActions(1.f/60.f);
            const FVector Velocity=Mode->Ball->GetPhysicsLinearVelocity();
            CheckShot(Prefix+TEXT("launches_at_contact"),Mode->Referee->ShotInFlight&&!PendingShot&&FMath::IsNearlyEqual(Velocity.Size2D(),Preview.Velocity.Size2D(),.2f));
            if(Kinds[I]==EErlingShotKind::TooHigh)
                CheckShot(Prefix+TEXT("overcharge_keeps_high_target"),PendingAimTarget.Z>ErlingPitch::CrossbarZ+22.f&&Velocity.Z>0);
            if(I>=4)CheckShot(Prefix+TEXT("maximum_speed_is_3200"),FMath::IsNearlyEqual(Velocity.Size2D(),3200.f,.2f));
        }
        else if(ShotStage==7)
        {
            CheckShot(TEXT("full_charge_flight_really_misses_high"),!Mode->Referee->Scored&&Mode->Referee->BallHidden&&Mode->Ball->GetComponentLocation().Z>ErlingPitch::ScoringMaxZ);
            PrepareShot();StartCharge();ChargeStarted=Now-.48f;
            Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now+.25f;
            Mode->Ball->SetWorldLocation(FVector(-90,35,28),false,nullptr,ETeleportType::TeleportPhysics);
            Mode->Ball->SetPhysicsLinearVelocity(FVector(820,0,0));ReleaseCharge();
            CheckShot(TEXT("queue_stores_converted_power_once"),ShotBufferActive&&!PendingShot&&FMath::IsNearlyEqual(ShotBufferSeconds,.96f,.001f));
            ChargeStarted=Now-10.f;ShotBufferStarted=Now-.5f;
            CheckShot(TEXT("queued_power_does_not_keep_charging"),FMath::IsNearlyEqual(GetShotChargePower(),.96f,.001f));
            if(UI)UI->RunUIChecks();
            const FVector Foot=Avatar->GetMesh()->GetSocketLocation(TEXT("foot_r"));
            Mode->Ball->SetWorldLocation(FVector(Foot.X+25.f,Foot.Y,28),false,nullptr,ETeleportType::TeleportPhysics);
            Mode->Ball->SetPhysicsLinearVelocity(FVector::ZeroVector);
            UpdateActions(1.f/60.f);
            // An under-bar shot is a normal kick: the recontact commits it, and it launches once the foot reaches the ball.
            CheckShot(TEXT("queued_underbar_recontact_commits_same_power"),!ShotBufferActive&&PendingShot&&Avatar->Action==AFootballPlayer::EAction::Kick&&
                FMath::IsNearlyEqual(PendingVelocity.Size2D(),2752.f,.2f));
            {
                const FName FootName=Avatar->CurrentAnimation==TEXT("Kick_Left")?TEXT("foot_l"):TEXT("foot_r");
                const FVector KickFoot=Avatar->GetMesh()->GetSocketLocation(FootName);
                Mode->Ball->SetWorldLocation(KickFoot+FVector(25,0,22),false,nullptr,ETeleportType::TeleportPhysics);
                Avatar->ActionElapsed=ShotContactTime;
            }
            UpdateActions(1.f/60.f);
            CheckShot(TEXT("queued_underbar_recontact_launches_same_power"),!PendingShot&&Mode->Referee->ShotInFlight&&
                FMath::IsNearlyEqual(Mode->Ball->GetPhysicsLinearVelocity().Size2D(),2752.f,.2f));
        }
        else
        {
            const bool Failed=Report.Contains(TEXT("FAIL"));
            ErlingTestRun::Finish(ShotsRun,TEXT("ERLING_SHOT_CHECKS_COMPLETE"),Report,Failed);return;
        }
        ++ShotStage;ShotCheckAt=Now+((ShotStage==4||ShotStage==7)?1.3f:.1f);return;
    }
    // Default -ErlingTest_Latest suite (including the *Only start-stage modes): watchdog runs before any early return.
    static ErlingTestRun::FState LatestRun;
    ErlingTestRun::Begin(LatestRun,TEXT("latest"),FPaths::ProjectSavedDir()/TEXT("runtime_checks_Latest.txt"));
    if(ErlingTestRun::Watchdog(LatestRun,TEXT("ERLING_LATEST_CHECKS_COMPLETE"),Report))return;
    static TArray<TWeakObjectPtr<AActor>> EvictedFinishedBalls;
    static bool JumpModelVisible=true,DemoTwoSteps=true,DemoContinuous=true,DemoVariedShotDistance=true,DemoShotRangeOk=true,DemoNoPostShotGlide=true;
    static float BallControlDribbleDistance=0.f,RunDribbleDistance=0.f,LastDemoShotAbsX=-1.f;
    static float DemoCarryMinGap=MAX_flt,DemoCarryMaxGap=0.f,DemoCarryMaxFootDistance=0.f,DemoCarryMaxRelativeSpeed=0.f;
    static int32 DemoCarrySamples=0;
    static FVector DemoWaitingBallAnchor=FVector::ZeroVector,ShotWindupStart=FVector::ZeroVector;
    static float DemoWaitingMaxDrift=0.f,DemoFirstReceiveGap=MAX_flt,DemoFirstReceiveFootDistance=MAX_flt,ShotWindupMaxDisplacement=0.f;
    static int32 DemoWaitingSamples=0,ShotWindupSamples=0;
    static bool DemoWaitingTracking=false;
    static int DemoShots=0,DemoGoalsBefore=0;
    static bool DemoLeft=false,DemoRight=false,DemoWasPending=false;
    static FVector LastDemoBall=FVector::ZeroVector,SettingsPlayerBefore=FVector::ZeroVector,SettingsBallBefore=FVector::ZeroVector,DemoPostShotPosition=FVector::ZeroVector,HeldBallPosition=FVector::ZeroVector;
    static float VideoTurnMinDirectionAhead=MAX_flt,VideoTurnMinBodyAhead=MAX_flt,VideoTurnMaxGap=0.f;
    static int32 VideoTurnSamples=0;
    static float SprintStressMinBodyAhead=MAX_flt,SprintStressMaxGap=0.f;
    static int32 SprintStressSamples=0,SprintStressLostControlFrames=0;
    // Observation coverage is measured in game time, not frames: the original frame
    // counts (>50, >4, >20) equal these spans at 60 FPS but cannot be reached at 20-30 FPS.
    static float SprintStressSampledTime=0.f,SprintChaseSampledTime=0.f,PivotSampledTime=0.f;
    static float SprintChaseMaxYawStep=0.f,SprintChasePreviousYaw=0.f;
    static int32 SprintChaseYawSamples=0;
    static bool SprintChaseYawPrimed=false;
    static float NaturalBufferCommitAge=-1.f,NaturalBufferMinFoot=MAX_flt;
    static bool NaturalBufferWasActive=false;
    static FVector PivotExpectedLocal=FVector::ZeroVector;
    static float PivotMaxLocalDrift=0.f;
    static int32 PivotSamples=0;
    static bool DemoPostShotTracking=false;
    static FString SettingsAnimationBefore;
    static float SettingsAnimationTimeBefore=0.f;
    static int PreviousDemoPhase=0,DemoTurns=0;
    static bool DemoTurnsPromptly=true,DemoKeepsShotInFlight=true;
    static float CloseTurnMinFoot=MAX_flt;
    if(TestStage_Latest==90&&Avatar)
        if(auto* M=GetWorld()->GetAuthGameMode<AFootballMode>();M&&M->Ball)
            CloseTurnMinFoot=FMath::Min(CloseTurnMinFoot,FMath::Min(FVector::Dist2D(M->Ball->GetComponentLocation(),Avatar->GetMesh()->GetSocketLocation(TEXT("foot_l"))),FVector::Dist2D(M->Ball->GetComponentLocation(),Avatar->GetMesh()->GetSocketLocation(TEXT("foot_r")))));
    static FVector ContactTestAnchor=FVector::ZeroVector;
    static float ContactTestMaxFreeDrift=0.f,ContactTestMinForwardSpeed=MAX_flt,ContactTestMinFoot=MAX_flt,ContactTestNextFrame=0.f;
    static bool ContactTestAcquired=false;
    static int32 ContactTestSamples=0,ContactTestFrame=0;
    static FVector TurnStart;
    static float TurnBegin=0,TurnReverseTime=-1,TurnMaxSide=0,TurnFreeSide=0,TurnFreeMinX=MAX_flt;
    static bool TurnAcquired=false;
    static float TurnNextFrame=0;static int32 TurnFrame=0;
    // Gamepad steering poses: camera mode, camera yaw and the held stick (Forward/Right axis values).
    static const int32 GamepadMoveCameraModes[]={0,0,0,2};
    static const float GamepadMoveYaws[]={0.f,120.f,180.f,0.f},GamepadMoveForward[]={1.f,0.f,0.f,1.f},GamepadMoveRight[]={0.f,1.f,-1.f,0.f};
    static const TCHAR* GamepadMoveNames[]={TEXT("yaw_0"),TEXT("yaw_120"),TEXT("yaw_180"),TEXT("pitch")};
    static int32 GamepadMoveRestoreCameraMode=0;
    static float GamepadMoveRestoreYaw=0.f,GamepadMoveFullSpeed=0.f,GamepadMoveFullIntent=0.f;
    // Leaving Settings without "Save and return": values captured before the check and written back after it.
    static float SettingsLeaveVolume=0.f,SettingsLeaveEffects=0.f,SettingsLeaveSensitivity=0.f;
    static int32 SettingsLeaveCamera=0,SettingsLeaveQuality=0;
    static bool SettingsLeaveTestSlot=false;
    if((TestStage_Latest==165||TestStage_Latest==167||TestStage_Latest==169)&&Avatar)
    {
        Forward(TestStage_Latest==165?0:-1);Right(TestStage_Latest==165?1:0);
        if(auto* M=GetWorld()->GetAuthGameMode<AFootballMode>();M&&M->Ball)
        {
            if(M->Possession->PossessionActive)TurnAcquired=true;
            if(!TurnAcquired){TurnFreeSide=FMath::Max(TurnFreeSide,FMath::Abs(M->Ball->GetPhysicsLinearVelocity().Y));TurnFreeMinX=FMath::Min(TurnFreeMinX,M->Ball->GetPhysicsLinearVelocity().X);}
            TurnMaxSide=FMath::Max(TurnMaxSide,FMath::Abs(Avatar->GetActorLocation().Y-TurnStart.Y));
            if(TurnReverseTime<0&&Avatar->GetVelocity().X< -150)TurnReverseTime=Now-TurnBegin;
            if(FParse::Param(FCommandLine::Get(),TEXT("TurnReview"))&&Now>=TurnNextFrame)
            {
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("TurnChecks")/FString::Printf(TEXT("turn_%d_%04d.png"),TestStage_Latest,TurnFrame++),true,false);
                TurnNextFrame=Now+.1f;
            }
        }
    }
    if((TestStage_Latest==157||TestStage_Latest==159)&&Avatar)
    {
        Forward(1);
        if(auto* M=GetWorld()->GetAuthGameMode<AFootballMode>();M&&M->Ball)
        {
            const FVector Position=M->Ball->GetComponentLocation();
            ContactTestMinFoot=FMath::Min(ContactTestMinFoot,FMath::Min(FVector::Dist2D(Position,Avatar->GetMesh()->GetSocketLocation(TEXT("foot_l"))),FVector::Dist2D(Position,Avatar->GetMesh()->GetSocketLocation(TEXT("foot_r")))));
            if(M->Possession->PossessionActive)ContactTestAcquired=true;
            if(!ContactTestAcquired)
            {
                ++ContactTestSamples;
                if(TestStage_Latest==157)ContactTestMaxFreeDrift=FMath::Max(ContactTestMaxFreeDrift,FVector::Dist2D(Position,ContactTestAnchor));
                else ContactTestMinForwardSpeed=FMath::Min(ContactTestMinForwardSpeed,M->Ball->GetPhysicsLinearVelocity().X);
            }
            if(FParse::Param(FCommandLine::Get(),TEXT("ContactOnly"))&&Now>=ContactTestNextFrame)
            {
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("ContactChecks")/FString::Printf(TEXT("frame_%04d.png"),ContactTestFrame++),true,false);
                ContactTestNextFrame=Now+.1f;
            }
        }
    }
    if(Avatar&&Avatar->PhysicalJump&&Avatar->JumpElapsed>.03f)
    {
        const float Offset=Avatar->GetMesh()->GetSocketLocation(TEXT("root")).Z-(Avatar->GetActorLocation().Z-96);
        if(FMath::Abs(Offset)>=100)UE_LOG(LogTemp,Warning,TEXT("JUMP_OFFSET clip=%s time=%f offset=%f"),*Avatar->CurrentAnimation,Avatar->AnimationTime,Offset);
        JumpModelVisible&=FMath::Abs(Offset)<100;
    }
    if((TestStage_Latest==49||TestStage_Latest==60)&&Avatar)
    {
        auto* M=GetWorld()->GetAuthGameMode<AFootballMode>();
        if(PreviousDemoPhase==1&&DemoPhase==3)
        {
            DemoTurns++;DemoTurnsPromptly&=Now-DemoShotAt<.85f;
            DemoKeepsShotInFlight&=M->Referee->ShotInFlight&&!PendingShot;
            UE_LOG(LogTemp,Display,TEXT("DEMO_TURN delay_from_shot_start=%f x=%f"),Now-DemoShotAt,Avatar->GetActorLocation().X);
        }
        PreviousDemoPhase=DemoPhase;
        if(PendingShot&&!DemoWasPending)
        {
            DemoShots++;DemoLeft|=Avatar->CurrentAnimation==TEXT("Kick_Left");DemoRight|=Avatar->CurrentAnimation==TEXT("Kick_Right");
            DemoTwoSteps&=Now-DemoReceiveAt>=.6f&&FVector::Dist2D(DemoReceivePosition,Avatar->GetActorLocation())>=250;
            const float ShotAbsX=FMath::Abs(Avatar->GetActorLocation().X);DemoShotRangeOk&=ShotAbsX>=470.f&&ShotAbsX<=2130.f;
            if(LastDemoShotAbsX>=0)DemoVariedShotDistance&=FMath::Abs(ShotAbsX-LastDemoShotAbsX)>120.f;LastDemoShotAbsX=ShotAbsX;
            UE_LOG(LogTemp,Display,TEXT("DEMO_SHOT foot=%s x=%f receive_time=%f travel=%f"),*Avatar->CurrentAnimation,Avatar->GetActorLocation().X,Now-DemoReceiveAt,FVector::Dist2D(DemoReceivePosition,Avatar->GetActorLocation()));
        }
        if(DemoWasPending&&!PendingShot&&DemoPhase==1){DemoPostShotPosition=Avatar->GetActorLocation();DemoPostShotTracking=true;}
        if(DemoPostShotTracking&&DemoPhase==1&&!PendingShot)DemoNoPostShotGlide&=FVector::Dist2D(DemoPostShotPosition,Avatar->GetActorLocation())<8.f;
        if(DemoPhase!=1)DemoPostShotTracking=false;
        if(PendingShot&&DemoWasPending)DemoContinuous&=FVector::Dist(LastDemoBall,M->Ball->GetComponentLocation())<60;
        if(DemoWaitingTracking&&M->Ball)
        {
            if(DemoPhase==0)
            {
                DemoWaitingMaxDrift=FMath::Max(DemoWaitingMaxDrift,FVector::Dist2D(DemoWaitingBallAnchor,M->Ball->GetComponentLocation()));
                DemoWaitingSamples++;
            }
            else if(DemoPhase==2)
            {
                DemoFirstReceiveGap=FVector::Dist2D(M->Ball->GetComponentLocation(),Avatar->GetActorLocation());
                if(Avatar->GetMesh())
                    DemoFirstReceiveFootDistance=FMath::Min(FVector::Dist2D(M->Ball->GetComponentLocation(),Avatar->GetMesh()->GetSocketLocation(TEXT("foot_l"))),FVector::Dist2D(M->Ball->GetComponentLocation(),Avatar->GetMesh()->GetSocketLocation(TEXT("foot_r"))));
                DemoWaitingTracking=false;
            }
        }
        if(DemoPhase==2&&M->Ball&&Now-DemoReceiveAt>.35f)
        {
            const float Gap=FVector::Dist2D(M->Ball->GetComponentLocation(),Avatar->GetActorLocation());
            DemoCarryMinGap=FMath::Min(DemoCarryMinGap,Gap);DemoCarryMaxGap=FMath::Max(DemoCarryMaxGap,Gap);
            if(Avatar->GetMesh())
            {
                const float FootDistance=FMath::Min(FVector::Dist2D(M->Ball->GetComponentLocation(),Avatar->GetMesh()->GetSocketLocation(TEXT("foot_l"))),FVector::Dist2D(M->Ball->GetComponentLocation(),Avatar->GetMesh()->GetSocketLocation(TEXT("foot_r"))));
                DemoCarryMaxFootDistance=FMath::Max(DemoCarryMaxFootDistance,FootDistance);
            }
            DemoCarryMaxRelativeSpeed=FMath::Max(DemoCarryMaxRelativeSpeed,(M->Ball->GetPhysicsLinearVelocity()-Avatar->GetVelocity()).Size2D());
            DemoCarrySamples++;
        }
        DemoWasPending=PendingShot;LastDemoBall=M->Ball->GetComponentLocation();
    }
    if(TestStage_Latest>=77&&TestStage_Latest<=79&&Avatar)
    {
        if(auto* M=GetWorld()->GetAuthGameMode<AFootballMode>();M&&M->Ball&&M->HasDribbleControl(Avatar))
        {
            FVector Rel=M->Ball->GetComponentLocation()-Avatar->GetActorLocation();Rel.Z=0;
            const FVector DribbleForward=M->Possession->DribbleDirection.GetSafeNormal2D();
            const FVector BodyForward=Avatar->GetActorForwardVector().GetSafeNormal2D();
            if(!DribbleForward.IsNearlyZero())VideoTurnMinDirectionAhead=FMath::Min(VideoTurnMinDirectionAhead,FVector::DotProduct(Rel,DribbleForward));
            if(!BodyForward.IsNearlyZero())VideoTurnMinBodyAhead=FMath::Min(VideoTurnMinBodyAhead,FVector::DotProduct(Rel,BodyForward));
            VideoTurnMaxGap=FMath::Max(VideoTurnMaxGap,Rel.Size2D());VideoTurnSamples++;
        }
    }
    if(TestStage_Latest>=81&&TestStage_Latest<=88&&Avatar)
    {
        if(auto* M=GetWorld()->GetAuthGameMode<AFootballMode>();M&&M->Ball)
        {
            FVector Rel=M->Ball->GetComponentLocation()-Avatar->GetActorLocation();Rel.Z=0;
            const FVector BodyForward=Avatar->GetActorForwardVector().GetSafeNormal2D();
            SprintStressMaxGap=FMath::Max(SprintStressMaxGap,Rel.Size2D());
            if(!BodyForward.IsNearlyZero())SprintStressMinBodyAhead=FMath::Min(SprintStressMinBodyAhead,FVector::DotProduct(Rel,BodyForward));
            if(!M->HasDribbleControl(Avatar))SprintStressLostControlFrames++;
            SprintStressSamples++;SprintStressSampledTime+=GetWorld()->GetDeltaSeconds();
        }
    }
    if(TestStage_Latest==97&&Avatar)
    {
        if(auto* M=GetWorld()->GetAuthGameMode<AFootballMode>();M&&M->Ball&&PendingShot)
        {
            ShotWindupMaxDisplacement=FMath::Max(ShotWindupMaxDisplacement,FVector::Dist2D(ShotWindupStart,M->Ball->GetComponentLocation()));
            ShotWindupSamples++;
        }
    }
    if(TestStage_Latest==102&&Avatar)
    {
        const float YawNow=Avatar->GetActorRotation().Yaw;
        if(SprintChaseYawPrimed)
            SprintChaseMaxYawStep=FMath::Max(SprintChaseMaxYawStep,FMath::Abs(FMath::FindDeltaAngleDegrees(SprintChasePreviousYaw,YawNow)));
        if(SprintChaseYawPrimed)SprintChaseSampledTime+=GetWorld()->GetDeltaSeconds();
        SprintChasePreviousYaw=YawNow;SprintChaseYawPrimed=true;SprintChaseYawSamples++;
    }
    if(TestStage_Latest==106&&Avatar)
    {
        if(auto* M=GetWorld()->GetAuthGameMode<AFootballMode>();M&&M->Ball)
        {
            const FVector Local=M->Ball->GetComponentLocation();
            const FVector CurrentLocal=Avatar->GetActorTransform().InverseTransformPosition(Local);
            PivotMaxLocalDrift=FMath::Max(PivotMaxLocalDrift,FVector::Dist2D(CurrentLocal,PivotExpectedLocal));
            PivotSamples++;PivotSampledTime+=GetWorld()->GetDeltaSeconds();
        }
    }
    if(TestStage_Latest==152&&Avatar)
    {
        if(auto* M=GetWorld()->GetAuthGameMode<AFootballMode>();M&&M->Ball&&Avatar->GetMesh())
        {
            const FVector Ball=M->Ball->GetComponentLocation();
            const float FootDistance=FMath::Min(FVector::Dist2D(Ball,Avatar->GetMesh()->GetSocketLocation(TEXT("foot_l"))),FVector::Dist2D(Ball,Avatar->GetMesh()->GetSocketLocation(TEXT("foot_r"))));
            NaturalBufferMinFoot=FMath::Min(NaturalBufferMinFoot,FootDistance);
            if(NaturalBufferWasActive&&!ShotBufferActive&&(PendingShot||M->Referee->ShotInFlight)&&NaturalBufferCommitAge<0.f)
                NaturalBufferCommitAge=Now-ShotBufferStarted;
            NaturalBufferWasActive=ShotBufferActive;
        }
    }
    if(TestStage_Latest==19||TestStage_Latest==20||TestStage_Latest==50||TestStage_Latest==51||TestStage_Latest==52||TestStage_Latest==64||TestStage_Latest==66||TestStage_Latest==69||TestStage_Latest==72||TestStage_Latest==73)Forward(1);
    if(TestStage_Latest==65||TestStage_Latest==67||TestStage_Latest==90)Forward(-1);
    if(TestStage_Latest==68)Right(1);
    if(TestStage_Latest==81||TestStage_Latest==85)Forward(1);
    if(TestStage_Latest==83||TestStage_Latest==87||TestStage_Latest==90||TestStage_Latest==92)Forward(-1);
    if(TestStage_Latest==82||TestStage_Latest==86)Right(1);
    if(TestStage_Latest==84||TestStage_Latest==88)Right(-1);
    if(TestStage_Latest==94)Right(1);
    // Axis input is consumed each frame. These turn tests must actually hold the
    // requested direction, rather than rely on the old remote ball attraction.
    if(TestStage_Latest==57||TestStage_Latest==77)Forward(1);
    if(TestStage_Latest==58||TestStage_Latest==78)Right(1);
    if(TestStage_Latest==79)Forward(-1);
    if(TestStage_Latest==102)Right(-1);
    if(TestStage_Latest==124)Forward(-1);
    if(TestStage_Latest==128)Right(-1);
    if(TestStage_Latest==144)Forward(-1);
    if(TestStage_Latest==171)Forward(1);
    if(TestStage_Latest==172){Forward(0);Right(1);}
    if(TestStage_Latest==173){Forward(-1);Right(0);}
    // Player camera checks re-send held keys every frame (the engine does): W, then A, then S.
    if(TestStage_Latest==208){Forward(1);Right(0);}
    if(TestStage_Latest==209)
    {
        Forward(0);Right(-1);
        if(Avatar){const float Facing=Avatar->GetActorRotation().Yaw;PlayerCameraTurnTotal+=FMath::FindDeltaAngleDegrees(PlayerCameraStartYaw,Facing);PlayerCameraStartYaw=Facing;}
    }
    if(TestStage_Latest==210){Forward(-1);Right(0);}
    if(TestStage_Latest>=180&&TestStage_Latest<=187&&Saved)
    {
        // A held stick: InputKey has marked the pad active and the engine re-sends both axes every frame.
        const int32 Pose=(TestStage_Latest-180)/2;const float Scale=(TestStage_Latest-180)%2?.5f:1.f;
        bUsingGamepadInput=true;TestDigitalMoveIntent=false;Saved->CameraMode=GamepadMoveCameraModes[Pose];Yaw=GamepadMoveYaws[Pose];
        Forward(GamepadMoveForward[Pose]*Scale);Right(GamepadMoveRight[Pose]*Scale);
    }
    // Stages 192/194 observe the avatar after a trap was cancelled; a resumed Kick_* gesture (or re-armed trap) latches here.
    static bool TrapCancelResumed=false;
    if((TestStage_Latest==192||TestStage_Latest==194)&&Avatar&&(Avatar->BallTrapActive||Avatar->CurrentAnimation.StartsWith(TEXT("Kick_"))))TrapCancelResumed=true;
    // Stage 203 watches the menu demo after a Pause->Main return from far off the pitch axis; a real receive latches here.
    static bool DemoReceivedAfterFarReturn=false;
    if(TestStage_Latest==203&&DemoPhase==2)DemoReceivedAfterFarReturn=true;
    if(TestAt==0){CelebrationOverride=TEXT("Salto_Shoot");if(FParse::Param(FCommandLine::Get(),TEXT("FinishedBallsOnly")))TestStage_Latest=177;else if(FParse::Param(FCommandLine::Get(),TEXT("GamepadMoveOnly")))TestStage_Latest=179;else if(FParse::Param(FCommandLine::Get(),TEXT("TrapCcdOnly")))TestStage_Latest=190;else if(FParse::Param(FCommandLine::Get(),TEXT("FpsClockOnly")))TestStage_Latest=195;else if(FParse::Param(FCommandLine::Get(),TEXT("DemoStateOnly")))TestStage_Latest=202;else if(FParse::Param(FCommandLine::Get(),TEXT("ContactOnly")))TestStage_Latest=156;else if(FParse::Param(FCommandLine::Get(),TEXT("DemoOnly")))TestStage_Latest=46;else if(FParse::Param(FCommandLine::Get(),TEXT("TortureOnly")))TestStage_Latest=123;else if(FParse::Param(FCommandLine::Get(),TEXT("ThinGeometryOnly")))TestStage_Latest=214;
        else if(FParse::Param(FCommandLine::Get(),TEXT("FaceOnly")))TestStage_Latest=219;else if(FParse::Value(FCommandLine::Get(),TEXT("LatestFromStage="),TestStage_Latest))ChangeScreen(EScreen::Game);TestAt=Now+4;return;}
    if(Now<TestAt)return;
    {
        // Stages 52-55 apply one frame of input and judge the next 0.05-0.12 s. The movement integrates the whole
        // frame after the stage code runs, so a hitch there became extra skid time. Pin the step for those stages
        // (a run started with -UseFixedTimeStep already is) and start them on the next, pinned frame.
        static const bool CommandLineFixedStep=FApp::UseFixedTimeStep();
        static bool PinnedStep=false;
        const bool NeedsPinnedStep=!CommandLineFixedStep&&TestStage_Latest>=52&&TestStage_Latest<=55;
        if(NeedsPinnedStep!=PinnedStep)
        {
            static bool SavedFixedRate=false;static float SavedRate=0.f;
            PinnedStep=NeedsPinnedStep;
            if(PinnedStep){SavedFixedRate=GEngine->bUseFixedFrameRate;SavedRate=GEngine->FixedFrameRate;GEngine->bUseFixedFrameRate=true;GEngine->FixedFrameRate=60.f;return;}
            GEngine->bUseFixedFrameRate=SavedFixedRate;GEngine->FixedFrameRate=SavedRate;
        }
    }
    auto* Mode=GetWorld()->GetAuthGameMode<AFootballMode>();
    if(!Avatar||!Mode||!Mode->Ball)return;
    float Wait=.8f;
    auto Check=[this](const TCHAR* Label,bool Pass){const FString Line=FString::Printf(TEXT("%s: %s\n"),Label,Pass?TEXT("PASS"):TEXT("FAIL"));Report+=Line;UE_LOG(LogTemp,Display,TEXT("CHECK %s"),*Line);};
    auto Screenshot=[](const TCHAR* Name){FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Screenshots_Latest")/(FString(Name)+TEXT(".png")),true,false);};
    auto PlaceBall=[&](){Mode->ResetBall();Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+Avatar->GetActorForwardVector()*125-FVector(0,0,74),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector::ZeroVector);};
    auto ResetPlayer=[&](){CancelPendingActions();Avatar->ClearAction();Avatar->PhysicalJump=false;Avatar->SetAnimation(TEXT("Idle_Breathe"));Avatar->AnimationBlend=1;Avatar->GetCharacterMovement()->StopMovementImmediately();Avatar->SetActorLocation(FVector(-350,0,100));Avatar->SetActorRotation(FRotator::ZeroRotator);KickCooldown=0;};
    auto PutBallAtNearestFoot=[&]()
    {
        const FVector Ball=Mode->Ball->GetComponentLocation();
        const FVector Left=Avatar->GetMesh()->GetSocketLocation(TEXT("foot_l"));
        const FVector RightFoot=Avatar->GetMesh()->GetSocketLocation(TEXT("foot_r"));
        const FVector Foot=FVector::Dist2D(Ball,Left)<=FVector::Dist2D(Ball,RightFoot)?Left:RightFoot;
        Mode->Ball->SetWorldLocation(FVector(Foot.X+38.f,Foot.Y,Mode->Ball->GetComponentLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);
        Mode->Ball->SetPhysicsLinearVelocity(FVector::ZeroVector);
    };
    auto BeginLooseBufferedShot=[&](float Power,const FVector& LoosePlanar)
    {
        ResetPlayer();Mode->ResetBall();SprintOn();MoveForward=0;MoveRight=0;Avatar->SetActorRotation(FRotator::ZeroRotator);
        const float BallZ=Mode->Ball->GetComponentLocation().Z;
        Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(125,0,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);
        Mode->Ball->SetPhysicsLinearVelocity(FVector::ZeroVector);
        StartCharge();ChargeStarted=Now-ErlingShot::HoldSecondsFromPower(Power);
        Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now+.2f;Mode->Possession->SprintKickPending=false;Mode->Possession->SprintContactUntil=0.f;Mode->Possession->SprintNextTouchAt=Now+2.f;
        Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(LoosePlanar.X,LoosePlanar.Y,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);
        Mode->Ball->SetPhysicsLinearVelocity(FVector(760,0,0));
        ReleaseCharge();
        SprintOff();
    };
    auto VisiblePose=[&](const TCHAR* Label)
    {
        TArray<USkeletalMeshComponent*> Parts=Avatar->Pieces;Parts.Add(Avatar->GetMesh());Parts.Add(Avatar->Face);
        float Min=MAX_flt,Max=-MAX_flt;
        for(auto* Part:Parts){TArray<FFinalSkinVertex> Vertices;Part->GetCPUSkinnedVertices(Vertices,0);for(const auto& V:Vertices){const float Z=Part->GetComponentTransform().TransformPosition(FVector(V.Position)).Z;Min=FMath::Min(Min,Z);Max=FMath::Max(Max,Z);}}
        UE_LOG(LogTemp,Display,TEXT("VISIBLE_POSE %s z=%f..%f actor=%f"),Label,Min,Max,Avatar->GetActorLocation().Z);
        Check(Label,FMath::IsFinite(Min)&&Min>-5&&Max<400&&Max-Min>80);
    };
    switch(TestStage_Latest)
    {
    case 0:
        Check(TEXT("all_17_animations"),Avatar->Animations.Num()==17);
        Check(TEXT("current_body"),Avatar->GetMesh()->GetSkeletalMeshAsset()->GetPathName().EndsWith(TEXT("SK_body.SK_body")));
        Check(TEXT("native_blending"),Cast<UErlingAnimInstance>(Avatar->GetMesh()->GetAnimInstance())!=nullptr);
        ChangeScreen(EScreen::Editor);Selection={1,0,1,1,1};Avatar->ApplyKit(Selection,Catalog);break;
    case 1:
        Screenshot(TEXT("01_Creator"));Check(TEXT("wardrobe_complete"),Avatar->Pieces.Num()==7&&Catalog.Num()==5);
        for(auto* P:Avatar->Pieces)if(P->GetSkeletalMeshAsset()->GetName()==TEXT("SK_shirt"))Check(TEXT("shirt_correctives_imported"),P->GetSkeletalMeshAsset()->GetMorphTargets().Num()>3800);
        ChangeScreen(EScreen::Game);ResetPlayer();PlaceBall();Avatar->SetActorRotation(FRotator(0,8,0));Avatar->GetCharacterMovement()->Velocity=FVector(510,0,0);TestPosition=Avatar->GetActorLocation();FireShot(1.f);
        Check(TEXT("underbar_shot_is_a_normal_kick"),FMath::IsNearlyEqual(Avatar->PlaybackRate,2.2f)&&Avatar->Action==AFootballPlayer::EAction::Kick&&
            (Avatar->CurrentAnimation==TEXT("Kick_Left")||Avatar->CurrentAnimation==TEXT("Kick_Right")));
        Check(TEXT("perfect_underbar_kick_without_goal_requirement"),Avatar->Action==AFootballPlayer::EAction::Kick&&FMath::Abs(PendingAimTarget.Y)>320.f);Wait=.55f;break;
    case 2:
        // The kick must physically reach the ball; it can no longer be fired remotely by a salto.
        Check(TEXT("underbar_kick_releases_ball_by_contact"),Mode->Referee->ShotInFlight||!PendingShot);
        Screenshot(TEXT("02_KickStart"));Wait=.9f;break;
    case 3:Screenshot(TEXT("03_KickFollowThrough"));Wait=1.6f;break;
    case 4:
        Check(TEXT("kick_unlocks"),!Avatar->IsMovementLocked());ResetPlayer();PlaceBall();
        Avatar->GetCharacterMovement()->Velocity=FVector(510,0,0);FireShot(1.5f);
        Check(TEXT("overcharged_shot_is_a_normal_kick"),Avatar->Action==AFootballPlayer::EAction::Kick);Wait=.65f;break;
    case 5:
        // Overcharging no longer trips the player; the shot just carries on like any other.
        Check(TEXT("overcharged_shot_never_trips"),Avatar->Action==AFootballPlayer::EAction::Kick||Avatar->Action==AFootballPlayer::EAction::None);
        Screenshot(TEXT("04_Overcharge"));Wait=2.5f;break;
    case 6:
        Check(TEXT("overcharged_shot_unlocks"),Avatar->Action==AFootballPlayer::EAction::None);
        ResetPlayer();Mode->ResetBall();Mode->Ball->SetWorldLocation(FVector(1500,1000,22));
        Avatar->GetCharacterMovement()->Velocity=FVector(510,0,0);Sprint=false;TestPosition=Avatar->GetActorLocation();SlidePressed();
        Check(TEXT("run_slide_started"),Avatar->Action==AFootballPlayer::EAction::Slide&&Avatar->SlideDistance==520);
        Check(TEXT("slide_twice_as_fast"),Avatar->ActionDuration<.76f);Wait=.6f;break;
    case 7:Screenshot(TEXT("05_Slide"));Wait=1.2f;break;
    case 8:
        {const float Travel=FVector::Dist2D(TestPosition,Avatar->GetActorLocation());UE_LOG(LogTemp,Display,TEXT("RUN_SLIDE_TRAVEL distance=%f expected=520"),Travel);Check(TEXT("run_slide_distance"),FMath::Abs(Travel-520)<25);}
        ResetPlayer();Avatar->GetCharacterMovement()->Velocity=FVector(765,0,0);Sprint=true;TestPosition=Avatar->GetActorLocation();SlidePressed();
        Check(TEXT("sprint_slide_distance_selected"),Avatar->SlideDistance==650);Wait=1.8f;break;
    case 9:
        Check(TEXT("sprint_slide_longer"),FMath::Abs(FVector::Dist2D(TestPosition,Avatar->GetActorLocation())-650)<25);
        ResetPlayer();PlaceBall();Avatar->GetCharacterMovement()->Velocity=FVector(510,0,0);SlidePressed();
        Check(TEXT("ball_blocks_slide"),Avatar->Action==AFootballPlayer::EAction::None);
        Avatar->GetCharacterMovement()->StopMovementImmediately();OnGoal(Avatar);JumpPressed();JumpReleased();
        Check(TEXT("goal_press_plays_salto_celebration"),Avatar->CurrentAnimation==TEXT("Salto_Shoot")&&Avatar->Action==AFootballPlayer::EAction::Celebrate&&GoalCelebrationUsed&&!GoalSpacePending);
        Check(TEXT("goal_salto_starts_after_the_shot"),FMath::IsNearlyEqual(Avatar->AnimationTime,AFootballPlayer::SaltoCelebrationStartSeconds,.02f));
        Check(TEXT("standing_celebration_hops_forward"),Avatar->ActionVelocity.Size2D()>=320.f);Wait=2.7f;break;
    case 10:
        ResetPlayer();Avatar->GetCharacterMovement()->Velocity=FVector(510,0,0);OnGoal(Avatar);JumpPressed();
        Check(TEXT("goal_press_while_running_plays_salto"),GoalCelebrationUsed&&Avatar->Action==AFootballPlayer::EAction::Celebrate&&Avatar->CurrentAnimation==TEXT("Salto_Shoot"));
        Check(TEXT("goal_salto_carries_the_run"),Avatar->IsMovementLocked()&&FMath::IsNearlyEqual(Avatar->ActionVelocity.Size2D(),510.f*1.15f,8.f));
        Screenshot(TEXT("06_Celebration"));Wait=3.2f;break;
    case 11:
        ResetPlayer();GoalCelebrationUsed=false;GoalUntil=GetWorld()->GetTimeSeconds()-.01f;JumpPressed();
        Check(TEXT("expired_goal_normal_jump"),Avatar->PhysicalJump&&!GoalSpacePending);Wait=.22f;break;
    case 12:
        Check(TEXT("physical_jump_airborne"),Avatar->GetCharacterMovement()->IsFalling());VisiblePose(TEXT("standing_jump_mesh_visible"));Screenshot(TEXT("07_Jump"));Wait=1.f;break;
    case 13:
        Check(TEXT("jump_lands"),!Avatar->GetCharacterMovement()->IsFalling());ResetPlayer();Wait=.1f;break;
    case 14:
        {
            // Random goal celebrations: all four are drawn and the same one never plays twice in a row.
            TSet<FString> Seen;bool NoRepeat=true,AllCelebrate=true;FString Previous;
            CelebrationOverride.Empty();
            for(int32 Draw=0;Draw<80;++Draw)
            {
                ResetPlayer();OnGoal(Avatar);JumpPressed();JumpReleased();
                AllCelebrate&=Avatar->Action==AFootballPlayer::EAction::Celebrate&&GoalCelebrationUsed;
                NoRepeat&=Avatar->CurrentAnimation!=Previous;Previous=Avatar->CurrentAnimation;Seen.Add(Previous);
            }
            CelebrationOverride=TEXT("Salto_Shoot");ResetPlayer();
            Check(TEXT("random_celebration_starts"),AllCelebrate);
            Check(TEXT("random_celebration_uses_all_four"),Seen.Num()==4&&Seen.Contains(TEXT("Salto_Shoot"))&&Seen.Contains(TEXT("Dance_Disco"))&&Seen.Contains(TEXT("Dance_Robot"))&&Seen.Contains(TEXT("Meme_Shrug")));
            Check(TEXT("random_celebration_never_repeats"),NoRepeat);
            break;
        }
    case 15:
        ResetPlayer();PlaceBall();FireShot(.5f);
        Check(TEXT("normal_shot_no_special"),Avatar->Action==AFootballPlayer::EAction::Kick);Wait=.45f;break;
    case 16:
        Check(TEXT("normal_shot_contact"),Mode->Referee->ShotInFlight&&!PendingShot);ResetPlayer();OnGoal(nullptr);GoalCelebrationUsed=true;OnGoal(nullptr);
        Check(TEXT("other_scorer_no_reward"),GoalCelebrationUsed);
        ChangeScreen(EScreen::Editor);Selection={1,3,1,1,1};Avatar->ApplyKit(Selection,Catalog);Wait=1.f;break;
    case 17:
        Screenshot(TEXT("08_CreatorFinal"));
        Check(TEXT("creator_after_gameplay"),Avatar->Pieces.Num()==7&&Avatar->FaceMaterial!=nullptr&&!Avatar->IsMovementLocked());
        {TArray<USkeletalMeshComponent*> Components=Avatar->Pieces;Components.Add(Avatar->GetMesh());Components.Add(Avatar->Face);
         float Min=MAX_flt,Max=-MAX_flt;bool Materials=true,Curves=false;
         for(auto* Piece:Components){Materials&=Piece->GetMaterial(0)!=nullptr;TArray<FFinalSkinVertex> V;Piece->GetCPUSkinnedVertices(V,0);for(const auto& P:V){const float Z=Piece->GetComponentTransform().TransformPosition(FVector(P.Position)).Z;Min=FMath::Min(Min,Z);Max=FMath::Max(Max,Z);}if(Piece->GetSkeletalMeshAsset()->GetName()==TEXT("SK_shirt"))for(const auto& Morph:Piece->GetSkeletalMeshAsset()->GetMorphTargets())if(Piece->GetAnimInstance()->GetCurveValue(Morph->GetFName())>.001f){Curves=true;break;}}
         UE_LOG(LogTemp,Display,TEXT("VISUAL_BOUNDS z=%f..%f actor=%s root=%s"),Min,Max,*Avatar->GetActorLocation().ToString(),*Avatar->GetMesh()->GetSocketLocation(TEXT("root")).ToString());
         Check(TEXT("materials_assigned"),Materials);Check(TEXT("live_corrective_curves"),Curves);Check(TEXT("feet_on_pitch"),Min>=-1&&Min<6);}
        break;
    case 18:
        ChangeScreen(EScreen::Game);ResetPlayer();Mode->ResetBall();Mode->Ball->SetWorldLocation(FVector(1500,1000,22));BallControlOn();Check(TEXT("ball_control_ignored_without_ball"),!BallControlHeld&&FMath::IsNearlyEqual(Avatar->GetCharacterMovement()->MaxWalkSpeed,500.f));PlaceBall();BallControlOn();Wait=1.2f;break;
    case 19:
        Check(TEXT("ball_control_modifier_and_animation"),BallControlHeld&&FMath::Abs(Avatar->GetVelocity().Size2D()-190)<5&&Avatar->CurrentAnimation==TEXT("Walk"));BallControlOff();SprintOn();Wait=1.2f;break;
    case 20:
        Check(TEXT("sprint_animation_and_speed"),Avatar->GetVelocity().Size2D()>750&&Avatar->CurrentAnimation==TEXT("Sprint"));SprintOff();Avatar->GetCharacterMovement()->StopMovementImmediately();Avatar->ConsumeMovementInputVector();Avatar->BeginTurn(90);Wait=.7f;break;
    case 21:
        Check(TEXT("turn_step_finishes"),!Avatar->TurningInPlace&&FMath::Abs(FMath::FindDeltaAngleDegrees(Avatar->GetActorRotation().Yaw,90))<2);
        ChangeScreen(EScreen::Editor);CycleAnimationPreview(1);Wait=.4f;break;
    case 22:
        Check(TEXT("creator_animation_preview"),Avatar->PreviewAnimation&&Avatar->AnimationTime>.1f);Cycle(0,-1);
        Check(TEXT("preview_preserves_wardrobe_switch"),Avatar->PreviewAnimation&&Avatar->Pieces.Num()==3);Cycle(0,1);
        Screenshot(TEXT("09_Preview"));break;
    case 23:
        Avatar->PreviewAnimation=true;Avatar->SetAnimation(TEXT("Salto_Shoot"),false);Avatar->AnimationTime=Avatar->Animations.FindRef(TEXT("Salto_Shoot"))->GetPlayLength()*.55f;Avatar->PlaybackRate=0;EditorZoom=.3f;Wait=.5f;break;
    case 24:Screenshot(TEXT("10_FlipClose"));break;
    case 25:
        // An in-place celebration started from a run: it eases the run-up out and is not interruptible by the held key.
        ChangeScreen(EScreen::Game);ResetPlayer();CelebrationOverride=TEXT("Dance_Disco");Avatar->GetCharacterMovement()->Velocity=FVector(510,0,0);
        OnGoal(Avatar);JumpPressed();JumpReleased();
        Check(TEXT("goal_dance_celebration_starts"),Avatar->Action==AFootballPlayer::EAction::Celebrate&&Avatar->CurrentAnimation==TEXT("Dance_Disco")&&Avatar->ActionInterruptible&&GoalCelebrationUsed);
        Check(TEXT("goal_dance_starts_from_the_run"),FMath::IsNearlyEqual(Avatar->ActionVelocity.Size2D(),510.f,8.f));
        TestPosition=Avatar->GetActorLocation();Wait=.6f;break;
    case 26:
        {
            const float Travel=FVector::Dist2D(TestPosition,Avatar->GetActorLocation());
            UE_LOG(LogTemp,Display,TEXT("GOAL_DANCE_STOP travel=%f speed=%f"),Travel,Avatar->GetVelocity().Size2D());
            Screenshot(TEXT("06b_GoalDance"));
            Check(TEXT("goal_dance_comes_to_rest"),Avatar->Action==AFootballPlayer::EAction::Celebrate&&Avatar->CurrentAnimation==TEXT("Dance_Disco")&&Avatar->GetVelocity().Size2D()<5.f&&Travel<150.f);
            Forward(1);Check(TEXT("goal_dance_new_movement_ends_it"),Avatar->Action==AFootballPlayer::EAction::None);Forward(0);
            bool Others=true;
            for(const TCHAR* Clip:{TEXT("Dance_Robot"),TEXT("Meme_Shrug")})
            {
                ResetPlayer();CelebrationOverride=Clip;OnGoal(Avatar);JumpPressed();JumpReleased();
                Others&=Avatar->Action==AFootballPlayer::EAction::Celebrate&&Avatar->CurrentAnimation==Clip&&Avatar->ActionDuration>1.5f;
            }
            Check(TEXT("goal_robot_and_shrug_celebrations_start"),Others);
            CelebrationOverride=TEXT("Salto_Shoot");ResetPlayer();break;
        }
    case 27:
        ChangeScreen(EScreen::Game);ResetPlayer();GoalCelebrationUsed=true;Mode->Ball->SetWorldLocation(FVector(1500,1000,22));
        Avatar->GetCharacterMovement()->Velocity=FVector(510,0,0);JumpPressed();JumpReleased();Wait=.22f;break;
    case 28:
        Check(TEXT("running_jump_airborne"),Avatar->GetCharacterMovement()->IsFalling());VisiblePose(TEXT("running_jump_mesh_visible"));Screenshot(TEXT("12_RunJump"));Wait=1.3f;break;
    case 29:
        ResetPlayer();GoalCelebrationUsed=true;Avatar->GetCharacterMovement()->Velocity=FVector(765,0,0);JumpPressed();JumpReleased();Wait=.22f;break;
    case 30:
        Check(TEXT("sprint_jump_airborne"),Avatar->GetCharacterMovement()->IsFalling());VisiblePose(TEXT("sprint_jump_mesh_visible"));Screenshot(TEXT("13_SprintJump"));Wait=1.3f;break;
    case 31:
        Check(TEXT("all_jump_frames_near_capsule"),JumpModelVisible);ResetPlayer();
        Avatar->StartAction(AFootballPlayer::EAction::Kick,TEXT("Kick_Right"),2.2f);OnGoal(Avatar);JumpPressed();
        Check(TEXT("goal_press_accepted_during_recovery"),GoalSpacePending);Wait=Avatar->ActionDuration+.15f;break;
    case 32:
        Check(TEXT("goal_celebration_starts_after_recovery"),GoalCelebrationUsed&&Avatar->Action==AFootballPlayer::EAction::Celebrate&&Avatar->CurrentAnimation==TEXT("Salto_Shoot")&&!GoalSpacePending);JumpReleased();ResetPlayer();break;
    case 33:
        MoveForward=1;Avatar->StartAction(AFootballPlayer::EAction::Emote,TEXT("Dance_Robot"),1.15f,0,true);Forward(1);
        Check(TEXT("existing_run_does_not_cancel_celebration"),Avatar->Action==AFootballPlayer::EAction::Emote);Forward(0);Forward(1);
        Check(TEXT("new_movement_cancels_ground_emote"),Avatar->Action==AFootballPlayer::EAction::None);Forward(0);ResetPlayer();break;
    case 34:case 36:case 38:case 40:case 42:case 44:
        {
            ResetPlayer();Avatar->GetCharacterMovement()->Velocity=FVector(510,0,0);OnGoal(Avatar);JumpPressed();
            JumpReleased();Wait=Avatar->ActionDuration*.5f;break;
        }
    case 35:case 37:case 39:case 41:case 43:case 45:
        {
            const FString Label=TEXT("goal_salto_celebration_visible");
            VisiblePose(*Label);Check(TEXT("goal_salto_celebration_persists"),Avatar->Action==AFootballPlayer::EAction::Celebrate&&Avatar->CurrentAnimation==TEXT("Salto_Shoot"));
            Screenshot(TEXT("Goal_Salto_Celebration"));break;
        }
    case 46:
        ResetPlayer();ChangeScreen(EScreen::Main);DemoPhase=0;DemoDirection=1;Mode->ResetBall();Avatar->SetActorLocation(FVector(-350,0,98));
        DemoCarryMinGap=MAX_flt;DemoCarryMaxGap=0.f;DemoCarryMaxFootDistance=0.f;DemoCarryMaxRelativeSpeed=0.f;DemoCarrySamples=0;
        DemoWaitingBallAnchor=Mode->Ball->GetComponentLocation();DemoWaitingMaxDrift=0.f;DemoWaitingSamples=0;DemoFirstReceiveGap=MAX_flt;DemoFirstReceiveFootDistance=MAX_flt;DemoWaitingTracking=true;Wait=.1f;break;
    case 47:Wait=.1f;break;
    case 48:Wait=15.f;break;
    case 49:
        Check(TEXT("demo_turns_without_extra_run"),DemoTurns>=2&&DemoTurnsPromptly);
        Check(TEXT("demo_turn_preserves_ball_flight"),DemoTurns>=2&&DemoKeepsShotInFlight);
        Check(TEXT("demo_receives_and_runs_two_steps"),DemoShots>=2&&DemoTwoSteps);
        Check(TEXT("demo_uses_both_feet"),DemoLeft&&DemoRight);
        Check(TEXT("demo_ball_windup_continuous"),DemoContinuous);Screenshot(TEXT("14_Demo"));
        Check(TEXT("demo_randomizes_shot_distance"),DemoShots>=2&&DemoVariedShotDistance);
        Check(TEXT("demo_never_shoots_beyond_penalty_line"),DemoShots>=2&&DemoShotRangeOk);
        Check(TEXT("demo_stops_gliding_after_shot"),DemoShots>=2&&DemoNoPostShotGlide);
        UE_LOG(LogTemp,Display,TEXT("DEMO_CARRY samples=%d min_gap=%f max_gap=%f max_foot_distance=%f max_relative_speed=%f"),DemoCarrySamples,DemoCarryMinGap,DemoCarryMaxGap,DemoCarryMaxFootDistance,DemoCarryMaxRelativeSpeed);
        UE_LOG(LogTemp,Display,TEXT("DEMO_WAITING samples=%d max_drift=%f receive_gap=%f receive_foot=%f"),DemoWaitingSamples,DemoWaitingMaxDrift,DemoFirstReceiveGap,DemoFirstReceiveFootDistance);
        Check(TEXT("demo_waiting_ball_stays_fixed_until_runner_arrives"),DemoWaitingSamples>5&&DemoWaitingMaxDrift<2.f);
        Check(TEXT("demo_dribble_starts_only_at_real_foot_contact"),DemoFirstReceiveGap<118.f&&DemoFirstReceiveFootDistance<=66.f);
        Check(TEXT("demo_background_ball_rolls_instead_of_sticking_to_boot"),DemoCarrySamples>100&&DemoCarryMaxFootDistance>70.f&&DemoCarryMaxRelativeSpeed>70.f);
        Saved->PauseInSettings=false;SettingsReturn=EScreen::Main;ChangeScreen(EScreen::Settings);Check(TEXT("settings_default_does_not_pause_world"),!IsPaused());ChangeScreen(EScreen::Main);Check(TEXT("settings_return_stays_unpaused"),!IsPaused());
        ChangeScreen(EScreen::Game);ResetPlayer();PlaceBall();BallControlOn();Wait=1.2f;break;
    case 50:
        BallControlDribbleDistance=FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation());
        {const float FootDistance=FMath::Min(FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetMesh()->GetSocketLocation(TEXT("foot_l"))),FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetMesh()->GetSocketLocation(TEXT("foot_r"))));
        UE_LOG(LogTemp,Display,TEXT("DRIBBLE_BALL_CONTROL player=%f foot=%f"),BallControlDribbleDistance,FootDistance);
        Check(TEXT("ball_control_dribble_close"),BallControlDribbleDistance<105.f);Check(TEXT("ball_control_dribble_tracks_foot"),FootDistance<80.f);}
        BallControlOff();Wait=1.2f;break;
    case 51:
        RunDribbleDistance=FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation());
        {const float FootDistance=FMath::Min(FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetMesh()->GetSocketLocation(TEXT("foot_l"))),FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetMesh()->GetSocketLocation(TEXT("foot_r"))));
        UE_LOG(LogTemp,Display,TEXT("DRIBBLE_RUN player=%f foot=%f"),RunDribbleDistance,FootDistance);
        Check(TEXT("run_dribble_close"),RunDribbleDistance<100.f&&RunDribbleDistance>BallControlDribbleDistance-10.f);Check(TEXT("run_dribble_tracks_foot"),FootDistance<80.f);}
        Mode->Possession->SprintDribbleTouchCount=0;Mode->Possession->DribbleMinFootClearance=MAX_flt;Mode->Possession->SprintDribbleMinDistance=MAX_flt;Mode->Possession->SprintDribbleMaxDistance=0;SprintOn();BallControlOn();Wait=2.4f;break;
    case 52:
        {const float SprintDistance=FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation());const float FootDistance=FMath::Min(FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetMesh()->GetSocketLocation(TEXT("foot_l"))),FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetMesh()->GetSocketLocation(TEXT("foot_r"))));
        UE_LOG(LogTemp,Display,TEXT("DRIBBLE_SPRINT player=%f foot=%f min=%f max=%f touches=%d"),SprintDistance,FootDistance,Mode->Possession->SprintDribbleMinDistance,Mode->Possession->SprintDribbleMaxDistance,Mode->Possession->SprintDribbleTouchCount);
        Check(TEXT("sprint_dribble_releases_forward"),Mode->Possession->SprintDribbleMaxDistance>RunDribbleDistance+20.f&&Mode->Possession->SprintDribbleMaxDistance<210.f);
        Check(TEXT("sprint_dribble_returns_for_touch"),Mode->Possession->SprintDribbleMinDistance<110.f&&Mode->Possession->SprintDribbleTouchCount>0);
        Check(TEXT("dribble_never_penetrates_feet"),Mode->Possession->DribbleMinFootClearance>=37.5f);
        Check(TEXT("sprint_touch_reaches_foot_surface"),Mode->Possession->DribbleMinFootClearance<=41.5f);}
        Check(TEXT("sprint_dribble_wins_over_ball_control"),Sprint&&BallControlHeld&&Avatar->GetCharacterMovement()->MaxWalkSpeed>700.f);
        Forward(0);SprintOff();BallControlOff();ResetPlayer();Avatar->ConsumeMovementInputVector();Saved->CameraMode=0;Yaw=0;Mode->Ball->SetWorldLocation(FVector(1500,1000,22),false,nullptr,ETeleportType::TeleportPhysics);
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(510,0,0);Move->LastMoveInputDirection=FVector(1,0,0);Move->TurnSkidRemaining=0;}Forward(-1);Wait=.05f;break;
    case 53:
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());UE_LOG(LogTemp,Display,TEXT("TURN_SKID remaining=%f velocity=%s input=%s mode=%d"),Move->TurnSkidRemaining,*Move->Velocity.ToString(),*Move->LastMoveInputDirection.ToString(),int32(Move->MovementMode));Check(TEXT("sharp_turn_starts_momentum_skid"),Move->TurnSkidRemaining>0.f);Check(TEXT("sharp_turn_keeps_some_momentum"),Move->Velocity.X>250.f);}
        Forward(0);ResetPlayer();CameraRig->PitchCameraLeadX=160.f;Avatar->GetCharacterMovement()->Velocity=FVector(-765,0,0);{const float Before=CameraRig->PitchCameraLeadX;CameraRig->UpdatePitchCameraLead(1.f/60.f);Check(TEXT("pitch_camera_lead_does_not_snap_on_direction_change"),CameraRig->PitchCameraLeadX>0.f&&FMath::Abs(CameraRig->PitchCameraLeadX-Before)<40.f);}
        Avatar->StartAction(AFootballPlayer::EAction::Kick,TEXT("Kick_Right"),2.2f);Avatar->EntryVelocity=FVector(510,0,0);Avatar->GetCharacterMovement()->Velocity=FVector::ZeroVector;CameraRig->PitchCameraLeadX=100.f;CameraRig->UpdatePitchCameraLead(1.f/60.f);Check(TEXT("pitch_camera_keeps_shot_momentum"),CameraRig->PitchCameraLeadX>=100.f);Avatar->ClearAction();
        ResetPlayer();Avatar->ConsumeMovementInputVector();Saved->CameraMode=0;Yaw=0;SprintOn();{auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(765,0,0);Move->LastMoveInputDirection=FVector(1,0,0);Move->TurnSkidRemaining=0;}Forward(-1);Wait=.05f;break;
    case 54:
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());UE_LOG(LogTemp,Display,TEXT("SPRINT_TURN_SKID remaining=%f velocity=%s"),Move->TurnSkidRemaining,*Move->Velocity.ToString());Check(TEXT("sprint_sharp_turn_skid"),Move->TurnSkidRemaining>.1f);Check(TEXT("sprint_turn_carries_more_momentum"),Move->Velocity.X>500.f);}
        Forward(0);SprintOff();ResetPlayer();{auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(200,0,0);Move->TurnSkidRemaining=.05f;}Wait=.12f;break;
    case 55:
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Check(TEXT("turn_skid_timer_expires_below_speed_threshold"),Move->TurnSkidRemaining<=0.f);}
        ResetPlayer();PlaceBall();Avatar->GetCharacterMovement()->Velocity=FVector(510,0,0);{auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->LastMoveInputDirection=FVector(1,0,0);Move->TurnSkidRemaining=.15f;}StartCharge();Forward(-1);Wait=.08f;break;
    case 56:
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Check(TEXT("shot_charge_disables_turn_skid"),Charging&&Move->TurnSkidRemaining<=0.f);}
        Charging=false;Forward(0);ResetPlayer();PlaceBall();BallControlOn();Forward(1);Wait=.5f;break;
    case 57:
        Forward(0);Right(1);Wait=.45f;break;
    case 58:
        {const float D=FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation());const float FootD=FMath::Min(FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetMesh()->GetSocketLocation(TEXT("foot_l"))),FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetMesh()->GetSocketLocation(TEXT("foot_r"))));
        UE_LOG(LogTemp,Display,TEXT("DRIBBLE_BALL_CONTROL_TURN player=%f foot=%f active=%d"),D,FootD,BallControlHeld?1:0);Check(TEXT("ball_control_stays_active_through_turn"),BallControlHeld);Check(TEXT("ball_control_dribble_stays_attached_through_turn"),D<95.f&&FootD<70.f);}
        Right(0);BallControlOff();ResetPlayer();ChangeScreen(EScreen::Main);DemoPhase=0;DemoDirection=1;DemoShotTargetX=500.f;DemoShots=0;DemoWasPending=false;PreviousDemoPhase=0;Mode->ResetBall();Avatar->SetActorLocation(FVector(-350,0,98));Wait=.5f;break;
    case 59:
        SettingsPlayerBefore=Avatar->GetActorLocation();SettingsBallBefore=Mode->Ball->GetComponentLocation();Saved->PauseInSettings=false;SettingsReturn=EScreen::Main;ChangeScreen(EScreen::Settings);Check(TEXT("pause_in_settings_off_is_live"),!IsPaused());Wait=3.f;break;
    case 60:
        Check(TEXT("settings_live_demo_player_moves"),FVector::Dist2D(SettingsPlayerBefore,Avatar->GetActorLocation())>100.f);Check(TEXT("settings_live_demo_still_kicks"),DemoShots>0);
        Saved->PauseInSettings=true;SetPause(true);Check(TEXT("pause_in_settings_on_pauses_world"),IsPaused());Wait=0.f;break;
    case 61:
        SettingsPlayerBefore=Avatar->GetActorLocation();SettingsBallBefore=Mode->Ball->GetComponentLocation();SettingsAnimationBefore=Avatar->CurrentAnimation;SettingsAnimationTimeBefore=Avatar->AnimationTime;Wait=0.f;break;
    case 62:
        Check(TEXT("paused_settings_preserves_player"),FVector::Dist(SettingsPlayerBefore,Avatar->GetActorLocation())<.1f);Check(TEXT("paused_settings_preserves_ball"),FVector::Dist(SettingsBallBefore,Mode->Ball->GetComponentLocation())<.1f);Check(TEXT("paused_settings_preserves_animation"),Avatar->CurrentAnimation==SettingsAnimationBefore&&FMath::Abs(Avatar->AnimationTime-SettingsAnimationTimeBefore)<.001f);
        Saved->PauseInSettings=false;SetPause(false);ChangeScreen(EScreen::Main);Check(TEXT("pause_in_settings_off_resumes_world"),!IsPaused());
        Saved->Language=0;Check(TEXT("language_english_text"),Localize(TEXT("Settings"),TEXT("Ustawienia"))==TEXT("Settings"));
        Saved->Language=1;Check(TEXT("language_polish_text"),Localize(TEXT("Settings"),TEXT("Ustawienia"))==TEXT("Ustawienia"));UGameplayStatics::SaveGameToSlot(Saved,TEXT("ErlingProfile_Test"),0);
        {auto Loaded=Cast<UFootballSave>(UGameplayStatics::LoadGameFromSlot(TEXT("ErlingProfile_Test"),0));Check(TEXT("language_persistence"),Loaded&&Loaded->Language==1);}
        Saved->Language=0;UGameplayStatics::SaveGameToSlot(Saved,TEXT("ErlingProfile_Test"),0);ResetPlayer();Wait=.1f;break;
    case 63:
        ChangeScreen(EScreen::Game);ResetPlayer();Saved->CameraMode=0;Yaw=0;MoveForward=0;MoveRight=0;PlaceBall();
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(510,0,0);Move->LastMoveInputDirection=FVector(1,0,0);Move->TurnSkidRemaining=0;}
        Forward(1);Wait=.35f;break;
    case 64:
        Forward(-1);Wait=.45f;break;
    case 65:
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());const float Distance=FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation());
        UE_LOG(LogTemp,Display,TEXT("POSSESSION_REVERSE_RUN distance=%f yaw=%f skid=%f"),Distance,Avatar->GetActorRotation().Yaw,Move->TurnSkidRemaining);
        Check(TEXT("run_reverse_keeps_dribble_control"),Distance<205.f&&Mode->HasDribbleControl(Avatar));Check(TEXT("run_reverse_suppresses_off_ball_skid"),Move->TurnSkidRemaining<=KINDA_SMALL_NUMBER);Check(TEXT("run_reverse_turns_player_with_ball"),Avatar->GetActorForwardVector().X<-.45f);}
        Forward(0);ResetPlayer();PlaceBall();SprintOn();{auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(765,0,0);Move->LastMoveInputDirection=FVector(1,0,0);Move->TurnSkidRemaining=0;}Forward(1);Wait=.45f;break;
    case 66:
        Forward(-1);Wait=.5f;break;
    case 67:
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());const float Distance=FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation());
        UE_LOG(LogTemp,Display,TEXT("POSSESSION_REVERSE_SPRINT distance=%f yaw=%f skid=%f"),Distance,Avatar->GetActorRotation().Yaw,Move->TurnSkidRemaining);
        Check(TEXT("sprint_reverse_keeps_ball_recoverable"),Distance<230.f&&Mode->HasDribbleControl(Avatar));Check(TEXT("sprint_reverse_uses_controlled_cut"),Move->TurnSkidRemaining<=KINDA_SMALL_NUMBER);}
        Forward(0);SprintOff();ResetPlayer();PlaceBall();SprintOn();Avatar->SetActorRotation(FRotator::ZeroRotator);
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(765,0,0);Move->LastMoveInputDirection=FVector(1,0,0);Move->TurnSkidRemaining=0;}
        Mode->Possession->DribbleDirection=FVector(1,0,0);Mode->Possession->SprintReleaseDirection=FVector(1,0,0);Mode->Possession->SprintReleaseUntil=Now+.3f;Mode->Ball->SetPhysicsLinearVelocity(FVector(1000,0,0));Right(1);Wait=.12f;break;
    case 68:
        {const FVector V=Mode->Ball->GetPhysicsLinearVelocity();const FVector Heading=V.GetSafeNormal2D();const float YawAbs=FMath::Abs(FMath::FindDeltaAngleDegrees(0.f,Avatar->GetActorRotation().Yaw));
        UE_LOG(LogTemp,Display,TEXT("SPRINT_RELEASE_TURN ball_velocity=%s actor_yaw=%f dribble_yaw=%f"),*V.ToString(),Avatar->GetActorRotation().Yaw,Mode->Possession->DribbleDirection.Rotation().Yaw);
        Check(TEXT("sprint_release_heading_ignores_new_input"),FVector::DotProduct(Heading,Mode->Possession->SprintReleaseDirection.GetSafeNormal2D())>.995f&&FMath::Abs(V.Y)<35.f);
        Check(TEXT("sprint_release_does_not_turn_runner_before_contact"),YawAbs<5.f);}
        Right(0);SprintOff();Mode->Possession->SprintReleaseUntil=0;ResetPlayer();MoveForward=1;MoveRight=1;TestDigitalMoveIntent=true;Avatar->SetActorRotation(FRotator::ZeroRotator);PlaceBall();FireShot(.5f);
        Check(TEXT("digital_diagonal_shot_is_assisted_on_target"),PendingShot&&PendingHasAim&&FMath::Abs(PendingAimTarget.Y)<319.f);
        Check(TEXT("digital_diagonal_shot_can_select_goal_corner"),FMath::Abs(PendingAimTarget.Y)>220.f);
        TestDigitalMoveIntent=false;ResetPlayer();Avatar->SetActorRotation(FRotator(0,20,0));PlaceBall();MoveForward=1;MoveRight=0;FireShot(.5f);
        Check(TEXT("full_stick_analog_shot_remains_unassisted"),PendingShot&&PendingHasAim&&FMath::Abs(PendingAimTarget.Y)>319.f);
        {
            // Same pose on the pad: the side at the goal line is pulled 75% of the way into the goal mouth.
            const float Raw=FMath::Abs(PendingAimTarget.Y),Full=Raw*292.f/FMath::Sqrt(Raw*Raw+292.f*292.f);
            ResetPlayer();Avatar->SetActorRotation(FRotator(0,20,0));PlaceBall();MoveForward=1;MoveRight=0;bUsingGamepadInput=true;FireShot(.5f);
            UE_LOG(LogTemp,Display,TEXT("GAMEPAD_SHOT_ASSIST raw=%f pad=%f expected=%f"),Raw,FMath::Abs(PendingAimTarget.Y),FMath::Lerp(Raw,Full,.75f));
            Check(TEXT("gamepad_shot_is_assisted_toward_goal"),PendingShot&&PendingHasAim&&FMath::Abs(FMath::Abs(PendingAimTarget.Y)-FMath::Lerp(Raw,Full,.75f))<.1f*Raw);
            bUsingGamepadInput=false;
        }
        MoveForward=0;MoveRight=0;ResetPlayer();PlaceBall();Avatar->BallTrapCount=0;Mode->Possession->LastPossessionDirection=FVector(1,0,0);
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(510,0,0);Move->LastMoveInputDirection=FVector(1,0,0);Move->TurnSkidRemaining=0;}Forward(1);Wait=.35f;break;
    case 69:
        Forward(0);Wait=.72f;break;
    case 70:
        {const FVector V=Mode->Ball->GetPhysicsLinearVelocity();const float D=FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation());const FVector Rel=Mode->Ball->GetComponentLocation()-Avatar->GetActorLocation();const float Ahead=FVector::DotProduct(Rel.GetSafeNormal2D(),Mode->Possession->LastPossessionDirection.GetSafeNormal2D())*Rel.Size2D();
        UE_LOG(LogTemp,Display,TEXT("BALL_TRAP stopped=%d velocity=%s distance=%f ahead=%f traps=%d"),Mode->Possession->BallStopped?1:0,*V.ToString(),D,Ahead,Avatar->BallTrapCount);
        Check(TEXT("releasing_move_traps_ball"),Mode->Possession->BallStopped&&Avatar->BallTrapCount>0);
        Check(TEXT("trapped_ball_is_stationary"),V.Size2D()<3.f);
        Check(TEXT("trapped_ball_stays_in_front_of_body"),Ahead>34.f&&D<105.f);}
        HeldBallPosition=Mode->Ball->GetComponentLocation();Wait=.4f;break;
    case 71:
        Check(TEXT("trapped_ball_does_not_roll_away"),FVector::Dist2D(HeldBallPosition,Mode->Ball->GetComponentLocation())<2.f&&Mode->Ball->GetPhysicsLinearVelocity().Size2D()<3.f);
        Avatar->SetActorRotation(FRotator(0,90,0));FireShot(.5f);
        {const FVector Remembered=Mode->Possession->LastPossessionDirection.GetSafeNormal2D();Check(TEXT("stopped_shot_uses_last_possession_direction"),PendingShot&&FVector::DotProduct(PendingVelocity.GetSafeNormal2D(),Remembered)>.94f);}
        ResetPlayer();PlaceBall();Mode->Possession->DribbleDirection=FVector(1,0,0);Mode->Possession->LastPossessionDirection=FVector(1,0,0);Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(8,0,-76),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector(160,0,0));Forward(1);Wait=.12f;break;
    case 72:
        {const FVector Rel=Mode->Ball->GetComponentLocation()-Avatar->GetActorLocation();const float Ahead=FVector::DotProduct(Rel,Mode->Possession->DribbleDirection.GetSafeNormal2D());
        UE_LOG(LogTemp,Display,TEXT("BODY_CORRIDOR ball_rel=%s ahead=%f"),*Rel.ToString(),Ahead);Check(TEXT("controlled_ball_cannot_sit_under_player"),Ahead>=34.f);}
        Forward(0);ResetPlayer();PlaceBall();SprintOn();{auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(765,0,0);Move->LastMoveInputDirection=FVector(1,0,0);Move->TurnSkidRemaining=0;}Forward(1);Wait=.45f;break;
    case 73:
        Forward(0);Wait=1.3f;break;
    case 74:
        {const float D=FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation());UE_LOG(LogTemp,Display,TEXT("SPRINT_STOP_FINAL distance=%f ball_v=%s player_v=%s pending=%d stopped=%d release_dir=%s age=%f"),D,*Mode->Ball->GetPhysicsLinearVelocity().ToString(),*Avatar->GetVelocity().ToString(),Mode->Possession->BallStopRequested?1:0,Mode->Possession->BallStopped?1:0,*Mode->Possession->SprintReleaseDirection.ToString(),Now-Mode->Possession->BallStopStarted);Check(TEXT("sprint_release_stop_recovers_ball"),Mode->Possession->BallStopped&&D<120.f);Check(TEXT("sprint_stop_ball_is_stationary"),Mode->Ball->GetPhysicsLinearVelocity().Size2D()<3.f);}
        SprintOff();ResetPlayer();PlaceBall();Mode->Possession->HadControlInput=true;Mode->Possession->DribbleDirection=FVector(1,0,0);Mode->Possession->LastPossessionDirection=FVector(1,0,0);Mode->Possession->SprintReleaseDirection=FVector(1,0,0);Mode->Possession->SprintReleaseUntil=Now+.18f;
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(765,0,0);Move->LastMoveInputDirection=FVector(1,0,0);}
        Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(130,0,-76),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector(900,0,0));MoveForward=0;MoveRight=0;Wait=.07f;break;
    case 75:
        {const FVector V=Mode->Ball->GetPhysicsLinearVelocity();const float D=FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation());
        UE_LOG(LogTemp,Display,TEXT("PENDING_STOP_RELEASE distance=%f velocity=%s pending=%d stopped=%d"),D,*V.ToString(),Mode->Possession->BallStopRequested?1:0,Mode->Possession->BallStopped?1:0);
        Check(TEXT("stop_request_does_not_recall_active_sprint_release"),Mode->Possession->BallStopRequested&&!Mode->Possession->BallStopped&&Mode->Possession->SprintReleaseUntil>Now&&FVector::DotProduct(V.GetSafeNormal2D(),Mode->Possession->SprintReleaseDirection.GetSafeNormal2D())>.995f&&FMath::Abs(V.Y)<25.f);}
        Wait=1.05f;break;
    case 76:
        {const float D=FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation());UE_LOG(LogTemp,Display,TEXT("PENDING_STOP_FINAL distance=%f ball_v=%s player_v=%s pending=%d stopped=%d release_until_delta=%f release_dir=%s age=%f"),D,*Mode->Ball->GetPhysicsLinearVelocity().ToString(),*Avatar->GetVelocity().ToString(),Mode->Possession->BallStopRequested?1:0,Mode->Possession->BallStopped?1:0,Mode->Possession->SprintReleaseUntil-Now,*Mode->Possession->SprintReleaseDirection.ToString(),Now-Mode->Possession->BallStopStarted);Check(TEXT("pending_stop_traps_after_release_reacquire"),Mode->Possession->BallStopped&&D<120.f&&Mode->Ball->GetPhysicsLinearVelocity().Size2D()<3.f);}
        SprintOff();Forward(0);Right(0);ResetPlayer();PlaceBall();Mode->Possession->DribbleMinDirectionAhead=MAX_flt;Mode->Possession->DribbleMinBodyAhead=MAX_flt;Mode->Possession->CarryFootSwitchCount=0;
        VideoTurnMinDirectionAhead=MAX_flt;VideoTurnMinBodyAhead=MAX_flt;VideoTurnMaxGap=0.f;VideoTurnSamples=0;Forward(1);Wait=.4f;break;
    case 77:
        Forward(0);Right(1);Wait=.45f;break;
    case 78:
        Right(0);Forward(-1);Wait=.45f;break;
    case 79:
        {const float FinalGap=FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation());
        UE_LOG(LogTemp,Display,TEXT("VIDEO_TURN_REGRESSION samples=%d min_dribble_ahead=%f min_body_ahead=%f max_gap=%f final_gap=%f foot_switches=%d"),VideoTurnSamples,VideoTurnMinDirectionAhead,VideoTurnMinBodyAhead,VideoTurnMaxGap,FinalGap,Mode->Possession->CarryFootSwitchCount);
        Check(TEXT("run_turn_ball_stays_ahead_of_dribble_heading"),VideoTurnSamples>20&&VideoTurnMinDirectionAhead>=8.f);
        Check(TEXT("run_turn_ball_never_lags_behind_body"),VideoTurnSamples>20&&VideoTurnMinBodyAhead>=0.f);
        Check(TEXT("run_turn_ball_never_needs_large_catch_up"),VideoTurnSamples>20&&VideoTurnMaxGap<125.f&&FinalGap<105.f);
        Check(TEXT("carry_foot_does_not_ping_pong_during_turn"),Mode->Possession->CarryFootSwitchCount<=4);}
        Forward(0);Right(0);Wait=.1f;break;
    case 80:
        ResetPlayer();PlaceBall();SprintOn();SprintStressMinBodyAhead=MAX_flt;SprintStressMaxGap=0.f;SprintStressSamples=0;SprintStressSampledTime=0.f;SprintStressLostControlFrames=0;
        Forward(1);Wait=.45f;break;
    case 81:Forward(0);Right(1);Wait=.16f;break;
    case 82:Right(0);Forward(-1);Wait=.16f;break;
    case 83:Forward(0);Right(-1);Wait=.16f;break;
    case 84:Right(0);Forward(1);Wait=.16f;break;
    case 85:Forward(0);Right(1);Wait=.16f;break;
    case 86:Right(0);Forward(-1);Wait=.16f;break;
    case 87:Forward(0);Right(-1);Wait=.16f;break;
    case 88:
        {const float FinalGap=FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation());
        UE_LOG(LogTemp,Display,TEXT("SPRINT_STRESS samples=%d sampled_time=%f lost_frames=%d min_body_ahead=%f max_gap=%f final_gap=%f"),SprintStressSamples,SprintStressSampledTime,SprintStressLostControlFrames,SprintStressMinBodyAhead,SprintStressMaxGap,FinalGap);
        Check(TEXT("sprint_rapid_turns_keep_ball_recoverable"),SprintStressSampledTime>50.f/60.f&&SprintStressLostControlFrames==0&&SprintStressMaxGap<250.f);
        Check(TEXT("sprint_rapid_turns_do_not_hide_ball_far_behind_body"),SprintStressSampledTime>50.f/60.f&&SprintStressMinBodyAhead>-70.f);
        Check(TEXT("sprint_rapid_turns_finish_with_ball_nearby"),FinalGap<180.f);}
        Forward(0);Right(0);SprintOff();Wait=.1f;break;
    case 89:
        ResetPlayer();PlaceBall();SprintOn();Mode->Possession->SprintDribbleTouchCount=0;Mode->Possession->DribbleDirection=FVector(1,0,0);Mode->Possession->SprintReleaseDirection=FVector(1,0,0);Mode->Possession->SprintReleaseUntil=Now+.3f;Mode->Possession->SprintNextTouchAt=0.f;
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(765,0,0);Move->LastMoveInputDirection=FVector(1,0,0);Move->TurnSkidRemaining=0;
        const FVector Foot=Avatar->GetMesh()->GetSocketLocation(TEXT("foot_l"));const float BallZ=Mode->Ball->GetComponentLocation().Z;
        Mode->Ball->SetWorldLocation(FVector(Foot.X+45.f,Foot.Y,BallZ),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector(900,0,0));}
        // Dispatch the touching pose now: the next physics/animation step can move
        // both feet and ball apart before the test ever presents this contact.
        Forward(-1);Mode->Dribble(Avatar,1.f/60.f);Wait=.14f;break;
    case 90:
        UE_LOG(LogTemp,Display,TEXT("CLOSE_TURN_CONTACT min_foot=%f"),CloseTurnMinFoot);
        {const FVector V=Mode->Ball->GetPhysicsLinearVelocity();const FVector Released=Mode->Possession->SprintReleaseDirection.GetSafeNormal2D();
        UE_LOG(LogTemp,Display,TEXT("SPRINT_CLOSE_TURN touch_count=%d release_dir=%s ball_v=%s release_delta=%f"),Mode->Possession->SprintDribbleTouchCount,*Released.ToString(),*V.ToString(),Mode->Possession->SprintReleaseUntil-Now);
        Check(TEXT("close_sprint_turn_reacquires_with_real_foot_contact"),Mode->Possession->SprintDribbleTouchCount>0&&FVector::DotProduct(Released,FVector::ForwardVector)<.995f);
        Check(TEXT("close_sprint_turn_releases_along_new_heading"),!Released.IsNearlyZero()&&FVector::DotProduct(V.GetSafeNormal2D(),Released)>.9f);}
        Forward(0);SprintOff();Wait=.1f;break;
    case 91:
        ResetPlayer();PlaceBall();SprintOn();Mode->Possession->SprintDribbleTouchCount=0;Mode->Possession->DribbleDirection=FVector(1,0,0);Mode->Possession->SprintReleaseDirection=FVector(1,0,0);Mode->Possession->SprintReleaseUntil=Now+.3f;Mode->Possession->SprintNextTouchAt=0.f;
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(765,0,0);Move->LastMoveInputDirection=FVector(1,0,0);Move->TurnSkidRemaining=0;
        const FVector Foot=Avatar->GetMesh()->GetSocketLocation(TEXT("foot_l"));const float BallZ=Mode->Ball->GetComponentLocation().Z;
        Mode->Ball->SetWorldLocation(FVector(Foot.X+68.f,Foot.Y,BallZ),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector(900,0,0));}
        Forward(-1);Wait=.08f;break;
    case 92:
        {const FVector V=Mode->Ball->GetPhysicsLinearVelocity();const FVector Released=Mode->Possession->SprintReleaseDirection.GetSafeNormal2D();
        UE_LOG(LogTemp,Display,TEXT("SPRINT_FALSE_RECONTACT touch_count=%d release_dir=%s ball_v=%s release_delta=%f"),Mode->Possession->SprintDribbleTouchCount,*Released.ToString(),*V.ToString(),Mode->Possession->SprintReleaseUntil-Now);
        Check(TEXT("sprint_release_does_not_recontact_from_remote_foot_distance"),Mode->Possession->SprintDribbleTouchCount==0&&Mode->Possession->SprintReleaseUntil>Now&&FVector::DotProduct(Released,FVector::ForwardVector)>.995f&&FVector::DotProduct(V.GetSafeNormal2D(),Released)>.995f);}
        Forward(0);SprintOff();Wait=.1f;break;
    case 93:
        ResetPlayer();PlaceBall();SprintOn();Mode->Possession->SprintDribbleTouchCount=0;Mode->Possession->DribbleDirection=FVector(1,0,0);Mode->Possession->SprintReleaseDirection=FVector(1,0,0);Mode->Possession->SprintReleaseUntil=Now-.01f;Mode->Possession->SprintNextTouchAt=Now+1.f;
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(765,0,0);Move->LastMoveInputDirection=FVector(1,0,0);Move->TurnSkidRemaining=0;
        const float BallZ=Mode->Ball->GetComponentLocation().Z;Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(160,0,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector(850,0,0));}
        Right(1);Wait=.08f;break;
    case 94:
        {const FVector V=Mode->Ball->GetPhysicsLinearVelocity();const FVector Released=Mode->Possession->SprintReleaseDirection.GetSafeNormal2D();
        UE_LOG(LogTemp,Display,TEXT("SPRINT_FAR_POST_RELEASE touch_count=%d release_dir=%s ball_v=%s gap=%f"),Mode->Possession->SprintDribbleTouchCount,*Released.ToString(),*V.ToString(),FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation()));
        Check(TEXT("far_sprint_ball_stays_free_until_real_reacquire"),Mode->Possession->SprintDribbleTouchCount==0&&FVector::DotProduct(V.GetSafeNormal2D(),Released)>.995f&&FMath::Abs(V.Y)<25.f);}
        Right(0);SprintOff();Wait=.1f;break;
    case 95:
        ResetPlayer();PlaceBall();SprintOn();Mode->Possession->SprintDribbleFoot=TEXT("foot_l");Mode->Possession->SprintLeadFoot=TEXT("foot_l");Mode->Possession->SprintContactUntil=Now+.2f;Mode->Possession->SprintReleaseUntil=Now+.3f;Mode->Possession->SprintNextTouchAt=Now+.2f;Mode->Possession->SprintKickPending=true;Mode->Possession->SprintReleaseDirection=FVector(1,0,0);
        {const bool Launched=Mode->LaunchShot(Avatar,FVector(1700,300,200));Check(TEXT("shot_launches_from_sprint_state"),Launched);
        Check(TEXT("shot_clears_stale_sprint_recovery_state"),Launched&&Mode->Possession->SprintReleaseDirection.IsNearlyZero()&&Mode->Possession->SprintReleaseUntil==0.f&&Mode->Possession->SprintContactUntil==0.f&&!Mode->Possession->SprintKickPending&&Mode->Possession->SprintDribbleFoot==NAME_None&&Mode->Possession->SprintLeadFoot==NAME_None);}
        SprintOff();Wait=.1f;break;
    case 96:
        ResetPlayer();Mode->ResetBall();Avatar->SetActorLocation(FVector(-350,0,100));Avatar->SetActorRotation(FRotator::ZeroRotator);MoveForward=0;MoveRight=0;
        {const FVector Start=Avatar->GetActorLocation()+Avatar->GetActorForwardVector()*132.f+Avatar->GetActorRightVector()*48.f-FVector(0,0,76.f);
        Mode->Ball->SetWorldLocation(Start,false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector::ZeroVector);ShotWindupStart=Start;ShotWindupMaxDisplacement=0.f;ShotWindupSamples=0;FireShot(.5f);
        Check(TEXT("shot_windup_started_from_offset_live_ball"),PendingShot);}
        Wait=FMath::Clamp(ShotContactTime*.45f,.02f,.06f);break;
    case 97:
        UE_LOG(LogTemp,Display,TEXT("SHOT_WINDUP_CONTINUITY samples=%d displacement=%f pending=%d contact_time=%f"),ShotWindupSamples,ShotWindupMaxDisplacement,PendingShot?1:0,ShotContactTime);
        Check(TEXT("shot_windup_does_not_teleport_ball_to_contact_marker"),ShotWindupSamples>0&&ShotWindupMaxDisplacement<24.f);
        Wait=.5f;break;
    case 98:
        Check(TEXT("physical_windup_still_launches_shot"),Mode->Referee->ShotInFlight&&!PendingShot&&Mode->Ball->GetPhysicsLinearVelocity().Size()>500.f);
        Wait=.1f;break;
    case 99:
        ResetPlayer();Mode->ResetBall();Avatar->SetActorLocation(FVector(-350,0,100));Avatar->SetActorRotation(FRotator::ZeroRotator);MoveForward=0;MoveRight=0;
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(765,0,0);Move->LastMoveInputDirection=FVector(1,0,0);Move->TurnSkidRemaining=0;
        const float BallZ=Mode->Ball->GetComponentLocation().Z;Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(195,0,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector(1050,0,0));
        FireShot(.5f);Check(TEXT("moving_outer_possession_shot_commits"),PendingShot);}
        Wait=.68f;break;
    case 100:
        {const float Gap=FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation());UE_LOG(LogTemp,Display,TEXT("COMMITTED_MOVING_SHOT gap=%f shot_in_flight=%d pending=%d ball_v=%s"),Gap,Mode->Referee->ShotInFlight?1:0,PendingShot?1:0,*Mode->Ball->GetPhysicsLinearVelocity().ToString());
        Check(TEXT("committed_moving_shot_launches_without_reacquire_teleport"),Mode->Referee->ShotInFlight&&!PendingShot&&Mode->Ball->GetPhysicsLinearVelocity().Size()>500.f);}
        Wait=.1f;break;
    case 101:
        ResetPlayer();PlaceBall();SprintOn();Mode->Possession->SprintDribbleTouchCount=0;Mode->Possession->DribbleDirection=FVector(1,0,0);Mode->Possession->SprintReleaseDirection=FVector(1,0,0);Mode->Possession->SprintReleaseUntil=Now+.35f;Mode->Possession->SprintNextTouchAt=Now+1.f;Mode->Possession->SprintKickPending=false;Mode->Possession->SprintContactUntil=0.f;
        SprintChaseMaxYawStep=0.f;SprintChasePreviousYaw=Avatar->GetActorRotation().Yaw;SprintChaseYawSamples=0;SprintChaseSampledTime=0.f;SprintChaseYawPrimed=false;
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(765,0,0);Move->LastMoveInputDirection=FVector(1,0,0);Move->TurnSkidRemaining=0;
        const float BallZ=Mode->Ball->GetComponentLocation().Z;Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(175,85,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector(860,0,0));}
        Right(-1);Wait=.12f;break;
    case 102:
        {FVector Gap=Mode->Ball->GetComponentLocation()-Avatar->GetActorLocation();Gap.Z=0;const FVector Chase=Gap.GetSafeNormal2D();const FVector Vel=Avatar->GetVelocity().GetSafeNormal2D();const FVector Facing=Avatar->GetActorForwardVector().GetSafeNormal2D();
        UE_LOG(LogTemp,Display,TEXT("SPRINT_CHASE_LOCK gap=%f chase=%s velocity=%s facing=%s input=%s pending=%d"),Gap.Size2D(),*Chase.ToString(),*Vel.ToString(),*Facing.ToString(),*GetMoveIntentWorld().ToString(),Mode->Possession->SprintKickPending?1:0);
        Check(TEXT("sprint_release_chase_ignores_steering_until_contact"),!Mode->Possession->SprintKickPending&&FVector::DotProduct(Vel,Chase)>.985f);
        Check(TEXT("sprint_release_chase_faces_ball"),FVector::DotProduct(Facing,Chase)>.96f);
        Check(TEXT("sprint_release_chase_rotation_is_smooth"),SprintChaseYawSamples>=3&&SprintChaseSampledTime>=3.f/60.f-KINDA_SMALL_NUMBER&&SprintChaseMaxYawStep<7.f);
        UE_LOG(LogTemp,Display,TEXT("SPRINT_CHASE_SMOOTH samples=%d sampled_time=%f max_yaw_step=%f"),SprintChaseYawSamples,SprintChaseSampledTime,SprintChaseMaxYawStep);}
        Right(0);SprintOff();Wait=.1f;break;
    case 103:
        ResetPlayer();PlaceBall();MoveForward=0;MoveRight=0;FireShot(.5f);
        Check(TEXT("missed_contact_shot_commits_before_ball_is_taken"),PendingShot);
        if(PendingShot)
        {
            const float BallZ=Mode->Ball->GetComponentLocation().Z;
            Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(900,500,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);
            Mode->Ball->SetPhysicsLinearVelocity(FVector::ZeroVector);
        }
        Wait=.72f;break;
    case 104:
        UE_LOG(LogTemp,Display,TEXT("SHOT_CANCEL_RECOVERY pending=%d in_flight=%d damping=%f gap=%f"),PendingShot?1:0,Mode->Referee->ShotInFlight?1:0,Mode->Ball->GetLinearDamping(),FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation()));
        Check(TEXT("missed_physical_shot_cancels_without_remote_launch"),!PendingShot&&!Mode->Referee->ShotInFlight);
        Check(TEXT("missed_physical_shot_restores_free_ball_damping"),FMath::IsNearlyEqual(Mode->Ball->GetLinearDamping(),.3f,.02f));
        Wait=.1f;break;
    case 105:
        ResetPlayer();Mode->ResetBall();MoveForward=0;MoveRight=0;Avatar->SetActorLocation(FVector(-350,0,100));Avatar->SetActorRotation(FRotator::ZeroRotator);Yaw=90.f;
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector::ZeroVector;Move->LastMoveInputDirection=FVector::ZeroVector;Move->TurnSkidRemaining=0;
        const FVector HoldWorld=Avatar->GetActorLocation()+FVector(56.f,14.f,-78.f);
        Mode->Ball->SetWorldLocation(HoldWorld,false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector::ZeroVector);Mode->Ball->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
        Mode->Possession->BallStopped=true;Mode->Possession->BallStopRequested=false;Mode->Possession->BallStopGesturePlayed=true;Mode->Possession->BallStopFoot=TEXT("foot_r");Mode->Possession->PossessionActive=true;Mode->Possession->HadControlInput=false;Mode->Possession->DribbleDirection=FVector::ForwardVector;Mode->Possession->LastPossessionDirection=FVector::ForwardVector;
        Mode->Possession->BallStopAnchor=Avatar->GetActorTransform().InverseTransformPosition(HoldWorld);PivotExpectedLocal=Mode->Possession->BallStopAnchor;PivotMaxLocalDrift=0.f;PivotSamples=0;PivotSampledTime=0.f;
        Avatar->BeginTurn(90.f);}
        Wait=.65f;break;
    case 106:
        {FVector Rel=Mode->Ball->GetComponentLocation()-Avatar->GetActorLocation();Rel.Z=0.f;const float Ahead=FVector::DotProduct(Rel,Avatar->GetActorForwardVector().GetSafeNormal2D());
        UE_LOG(LogTemp,Display,TEXT("PIVOT_BALL_HOLD samples=%d sampled_time=%f local_drift=%f ahead=%f gap=%f yaw=%f"),PivotSamples,PivotSampledTime,PivotMaxLocalDrift,Ahead,Rel.Size2D(),Avatar->GetActorRotation().Yaw);
        Check(TEXT("stopped_ball_rotates_with_player_in_place"),PivotSampledTime>20.f/60.f&&PivotMaxLocalDrift<3.f&&Ahead>35.f);
        Check(TEXT("pivot_preserves_stationary_shot_direction_memory"),FVector::DotProduct(Mode->Possession->LastPossessionDirection.GetSafeNormal2D(),FVector::ForwardVector)>.98f);
        Check(TEXT("pivot_syncs_dribble_heading_to_body"),FVector::DotProduct(Mode->Possession->DribbleDirection.GetSafeNormal2D(),Avatar->GetActorForwardVector().GetSafeNormal2D())>.98f);}
        Forward(1);Wait=.12f;break;
    case 107:
        {FVector Rel=Mode->Ball->GetComponentLocation()-Avatar->GetActorLocation();Rel.Z=0.f;const float Ahead=FVector::DotProduct(Rel,Avatar->GetActorForwardVector().GetSafeNormal2D());
        UE_LOG(LogTemp,Display,TEXT("PIVOT_MOVE_RESUME ahead=%f gap=%f ball_v=%s"),Ahead,Rel.Size2D(),*Mode->Ball->GetPhysicsLinearVelocity().ToString());
        Check(TEXT("moving_after_pivot_does_not_snap_ball_from_behind"),Ahead>8.f&&Rel.Size2D()<125.f);}
        Forward(0);Yaw=0.f;Wait=.1f;break;
    case 108:
        ResetPlayer();Mode->ResetBall();MoveForward=0;MoveRight=0;Avatar->SetActorLocation(FVector(-350,0,100));Avatar->SetActorRotation(FRotator::ZeroRotator);
        {const float BallZ=Mode->Ball->GetComponentLocation().Z;Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(125,0,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector::ZeroVector);
        StartCharge();Check(TEXT("shot_charge_arms_while_in_possession"),Charging&&ShotChargeArmed);
        ChargeStarted=Now-ErlingShot::HoldSecondsFromPower(.72f);Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now+.25f;Mode->Possession->SprintKickPending=false;Mode->Possession->SprintContactUntil=0.f;
        Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(260,35,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector(820,0,0));ReleaseCharge();}
        Check(TEXT("shot_release_buffers_when_sprint_touch_is_temporarily_loose"),!Charging&&ShotBufferActive&&!PendingShot&&ShotBufferSeconds>.65f&&ShotBufferSeconds<.8f);
        Wait=.2f;break;
    case 109:
        Check(TEXT("buffered_shot_survives_without_immediate_recontact"),ShotBufferActive&&!PendingShot&&!Mode->Referee->ShotInFlight);
        SprintOff();Avatar->GetCharacterMovement()->StopMovementImmediately();
        {const FVector Foot=Avatar->GetMesh()->GetSocketLocation(TEXT("foot_r"));const float BallZ=Mode->Ball->GetComponentLocation().Z;
        Mode->Ball->SetWorldLocation(FVector(Foot.X+42.f,Foot.Y,BallZ),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector::ZeroVector);}
        Wait=.08f;break;
    case 110:
        Check(TEXT("buffered_shot_commits_at_next_real_foot_contact"),!ShotBufferActive&&PendingShot&&Avatar->Action==AFootballPlayer::EAction::Kick);
        Wait=.7f;break;
    case 111:
        Check(TEXT("buffered_shot_eventually_launches"),Mode->Referee->ShotInFlight&&!PendingShot&&Mode->Ball->GetPhysicsLinearVelocity().Size()>500.f);
        ResetPlayer();Mode->ResetBall();SprintOn();MoveForward=0;MoveRight=0;
        {const float BallZ=Mode->Ball->GetComponentLocation().Z;Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(125,0,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);StartCharge();ChargeStarted=Now-ErlingShot::HoldSecondsFromPower(.5f);
        Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now+.2f;Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(310,120,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);ReleaseCharge();SprintOff();}
        Check(TEXT("shot_timeout_scenario_starts_buffered"),ShotBufferActive);Wait=ShotBufferWindow+.12f;break;
    case 112:
        UE_LOG(LogTemp,Display,TEXT("SHOT_BUFFER_TIMEOUT active=%d pending=%d in_flight=%d age=%f window=%f"),ShotBufferActive?1:0,PendingShot?1:0,Mode->Referee->ShotInFlight?1:0,Now-ShotBufferStarted,ShotBufferWindow);
        Check(TEXT("buffered_shot_expires_without_contact"),!ShotBufferActive&&!PendingShot&&!Mode->Referee->ShotInFlight);
        Wait=.1f;break;
    case 113:
        ResetPlayer();Mode->ResetBall();SprintOn();MoveForward=0;MoveRight=0;
        {const float BallZ=Mode->Ball->GetComponentLocation().Z;Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now+.12f;
        Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(300,25,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector(760,0,0));StartCharge();}
        Check(TEXT("shot_charge_can_arm_during_recent_recoverable_sprint_touch"),Charging&&ShotChargeArmed);Charging=false;ShotChargeArmed=false;Wait=.1f;break;
    case 114:
        Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now-2.f;
        {const float BallZ=Mode->Ball->GetComponentLocation().Z;Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(300,25,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);StartCharge();}
        Check(TEXT("shot_charge_does_not_arm_from_stale_sprint_release_state"),!Charging&&!ShotChargeArmed);SprintOff();Wait=.1f;break;
    case 115:
        ResetPlayer();Mode->ResetBall();SprintOn();MoveForward=0;MoveRight=0;Avatar->SetActorRotation(FRotator::ZeroRotator);
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(765,0,0);Move->LastMoveInputDirection=FVector(1,0,0);Move->TurnSkidRemaining=0;
        const float BallZ=Mode->Ball->GetComponentLocation().Z;Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now+.22f;Mode->Possession->SprintKickPending=false;Mode->Possession->SprintContactUntil=0.f;
        Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(285,95,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector(820,0,0));StartCharge();}
        Check(TEXT("charging_arms_on_recoverable_sprint_touch"),Charging&&ShotChargeArmed&&Mode->IsRecoverableSprintTouch(Avatar));
        Right(-1);Wait=.12f;break;
    case 116:
        {FVector Gap=Mode->Ball->GetComponentLocation()-Avatar->GetActorLocation();Gap.Z=0.f;const FVector Chase=Gap.GetSafeNormal2D();const FVector Velocity=Avatar->GetVelocity().GetSafeNormal2D();const FVector Facing=Avatar->GetActorForwardVector().GetSafeNormal2D();
        UE_LOG(LogTemp,Display,TEXT("CHARGING_SPRINT_CHASE gap=%f chase=%s velocity=%s facing=%s charging=%d"),Gap.Size2D(),*Chase.ToString(),*Velocity.ToString(),*Facing.ToString(),Charging?1:0);
        Check(TEXT("charging_preserves_sprint_release_chase"),Charging&&FVector::DotProduct(Velocity,Chase)>.985f);
        Check(TEXT("charging_preserves_sprint_release_facing"),Charging&&FVector::DotProduct(Facing,Chase)>.95f);}
        Right(0);Charging=false;ShotChargeArmed=false;SprintOff();Wait=.1f;break;
    case 117:
        ResetPlayer();Mode->ResetBall();SprintOn();MoveForward=0;MoveRight=0;
        {const float BallZ=Mode->Ball->GetComponentLocation().Z;Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now-1.5f;Mode->Possession->SprintKickPending=false;Mode->Possession->SprintContactUntil=0.f;Mode->Possession->SprintNextTouchAt=Now+1.f;
        Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(300,0,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);Mode->Dribble(Avatar,.016f);}
        Check(TEXT("expired_sprint_release_state_is_cleared"),Mode->Possession->SprintReleaseDirection.IsNearlyZero()&&Mode->Possession->SprintReleaseUntil==0.f&&Mode->Possession->SprintContactUntil==0.f&&!Mode->Possession->SprintKickPending);
        Wait=.1f;break;
    case 118:
        Mode->ResetBall();Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now+.2f;Mode->Possession->SprintKickPending=false;Mode->Possession->SprintContactUntil=0.f;Mode->Possession->SprintNextTouchAt=Now+1.f;
        {const float BallZ=Mode->Ball->GetComponentLocation().Z;Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(460,0,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);Mode->Dribble(Avatar,.016f);}
        Check(TEXT("hard_lost_sprint_release_state_is_cleared"),Mode->Possession->SprintReleaseDirection.IsNearlyZero()&&Mode->Possession->SprintReleaseUntil==0.f&&Mode->Possession->SprintContactUntil==0.f&&!Mode->Possession->SprintKickPending);
        SprintOff();Wait=.1f;break;
    case 119:
        ResetPlayer();Mode->ResetBall();SprintOn();MoveForward=0;MoveRight=0;TestDigitalMoveIntent=false;Avatar->SetActorRotation(FRotator::ZeroRotator);
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(765,0,0);Move->LastMoveInputDirection=FVector::ForwardVector;Move->TurnSkidRemaining=0;
        const float BallZ=Mode->Ball->GetComponentLocation().Z;Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now+.22f;Mode->Possession->SprintKickPending=false;Mode->Possession->SprintContactUntil=0.f;
        Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(285,95,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector(820,0,0));StartCharge();}
        Check(TEXT("analog_charge_caches_pre_chase_shot_aim"),Charging&&FVector::DotProduct(ShotChargeAimDirection,FVector::ForwardVector)>.995f);
        Right(-1);Wait=.12f;break;
    case 120:
        {const float FacingYaw=Avatar->GetActorRotation().Yaw;ReleaseCharge();
        Check(TEXT("analog_charge_can_face_ball_without_overwriting_aim"),ShotBufferActive&&FMath::Abs(FacingYaw)>2.f&&FVector::DotProduct(ShotBufferAimDirection,FVector::ForwardVector)>.995f);
        Right(0);SprintOff();Avatar->GetCharacterMovement()->StopMovementImmediately();
        const FVector Foot=Avatar->GetMesh()->GetSocketLocation(TEXT("foot_r"));const float BallZ=Mode->Ball->GetComponentLocation().Z;
        Mode->Ball->SetWorldLocation(FVector(Foot.X+42.f,Foot.Y,BallZ),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector::ZeroVector);}
        Wait=.08f;break;
    case 121:
        {const FVector ShotHeading=PendingVelocity.GetSafeNormal2D();
        UE_LOG(LogTemp,Display,TEXT("BUFFERED_ANALOG_AIM actor_yaw=%f cached=%s shot=%s"),Avatar->GetActorRotation().Yaw,*ShotBufferAimDirection.ToString(),*ShotHeading.ToString());
        Check(TEXT("buffered_analog_shot_preserves_pre_chase_aim"),PendingShot&&FVector::DotProduct(ShotHeading,FVector::ForwardVector)>.98f);}
        Wait=.7f;break;
    case 122:
        Check(TEXT("buffered_analog_shot_launches_after_preserved_aim"),Mode->Referee->ShotInFlight&&!PendingShot);
        TestDigitalMoveIntent=false;Wait=.1f;break;
    case 123:
        ResetPlayer();Mode->ResetBall();Mode->Referee->LastShot=-10.f;SprintOn();MoveForward=0;MoveRight=0;Avatar->SetActorRotation(FRotator::ZeroRotator);
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(765,0,0);Move->LastMoveInputDirection=FVector::ForwardVector;Move->TurnSkidRemaining=0;
        const float BallZ=Mode->Ball->GetComponentLocation().Z;Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now+.28f;Mode->Possession->SprintKickPending=false;Mode->Possession->SprintContactUntil=0.f;Mode->Possession->SprintNextTouchAt=Now+1.f;
        Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(190,20,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector(830,0,0));StartCharge();}
        Check(TEXT("torture_180_charge_arms_during_release"),Charging&&ShotChargeArmed);Forward(-1);Wait=.22f;break;
    case 124:
        {FVector Gap=Mode->Ball->GetComponentLocation()-Avatar->GetActorLocation();Gap.Z=0.f;const FVector Chase=Gap.GetSafeNormal2D();const FVector Vel=Avatar->GetVelocity().GetSafeNormal2D();const FVector Facing=Avatar->GetActorForwardVector().GetSafeNormal2D();const FVector BallHeading=Mode->Ball->GetPhysicsLinearVelocity().GetSafeNormal2D();
        UE_LOG(LogTemp,Display,TEXT("TORTURE_180_CHARGE gap=%f chase_dot=%f facing_dot=%f ball=%s cached=%s"),Gap.Size2D(),FVector::DotProduct(Vel,Chase),FVector::DotProduct(Facing,Chase),*BallHeading.ToString(),*ShotChargeAimDirection.ToString());
        Check(TEXT("torture_180_charge_keeps_runner_on_ball"),Charging&&Gap.Size2D()<420.f&&FVector::DotProduct(Vel,Chase)>.98f&&FVector::DotProduct(Facing,Chase)>.93f);
        Check(TEXT("torture_180_charge_does_not_steer_free_ball"),FVector::DotProduct(BallHeading,FVector::ForwardVector)>.995f&&FMath::Abs(Mode->Ball->GetPhysicsLinearVelocity().Y)<25.f);
        Check(TEXT("torture_180_charge_preserves_pre_turn_aim"),FVector::DotProduct(ShotChargeAimDirection,FVector::ForwardVector)>.995f);
        ReleaseCharge();Forward(0);
        Check(TEXT("torture_180_release_keeps_shot_command"),PendingShot||ShotBufferActive);
        if(ShotBufferActive)PutBallAtNearestFoot();}
        Wait=.08f;break;
    case 125:
        Check(TEXT("torture_180_shot_commits_on_recontact"),PendingShot||Mode->Referee->ShotInFlight);
        Wait=.75f;break;
    case 126:
        Check(TEXT("torture_180_shot_launches_once_and_clears_recovery"),Mode->Referee->ShotInFlight&&!PendingShot&&Mode->Possession->SprintReleaseDirection.IsNearlyZero()&&!Mode->Possession->SprintKickPending&&Mode->Possession->SprintContactUntil==0.f);
        SprintOff();Forward(0);Wait=.1f;break;
    case 127:
        ResetPlayer();Mode->ResetBall();Mode->Referee->LastShot=-10.f;SprintOn();MoveForward=0;MoveRight=0;TestDigitalMoveIntent=false;Avatar->SetActorRotation(FRotator(0,30,0));
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(765,0,0);Move->LastMoveInputDirection=FVector::ForwardVector;Move->TurnSkidRemaining=0;
        const float BallZ=Mode->Ball->GetComponentLocation().Z;Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now+.3f;Mode->Possession->SprintKickPending=false;Mode->Possession->SprintContactUntil=0.f;Mode->Possession->SprintNextTouchAt=Now+1.f;
        Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(280,-90,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector(820,0,0));StartCharge();}
        Check(TEXT("angled_release_shot_caches_analog_aim"),Charging&&FMath::Abs(ShotChargeAimDirection.Rotation().Yaw-30.f)<1.f);Right(-1);Wait=.18f;break;
    case 128:
        {const FVector BallHeading=Mode->Ball->GetPhysicsLinearVelocity().GetSafeNormal2D();const float FacingYaw=Avatar->GetActorRotation().Yaw;const FVector CachedAim=ShotChargeAimDirection;
        UE_LOG(LogTemp,Display,TEXT("TORTURE_ANGLED_RELEASE facing_yaw=%f cached_yaw=%f ball=%s"),FacingYaw,CachedAim.Rotation().Yaw,*BallHeading.ToString());
        Check(TEXT("angled_release_charge_keeps_ball_ballistic"),FVector::DotProduct(BallHeading,FVector::ForwardVector)>.995f&&FMath::Abs(Mode->Ball->GetPhysicsLinearVelocity().Y)<25.f);
        Check(TEXT("angled_release_chase_can_rotate_body_without_aim_drift"),FMath::Abs(FMath::FindDeltaAngleDegrees(30.f,FacingYaw))>4.f&&FMath::Abs(FMath::FindDeltaAngleDegrees(30.f,CachedAim.Rotation().Yaw))<1.f);
        ReleaseCharge();Right(0);Check(TEXT("angled_release_shot_buffers_until_contact"),ShotBufferActive&&!PendingShot);
        PutBallAtNearestFoot();}
        Wait=.08f;break;
    case 129:
        {const float Error=FMath::Abs(FMath::FindDeltaAngleDegrees(30.f,PendingVelocity.GetSafeNormal2D().Rotation().Yaw));
        UE_LOG(LogTemp,Display,TEXT("TORTURE_ANGLED_SHOT pending=%d yaw=%f error=%f"),PendingShot?1:0,PendingVelocity.GetSafeNormal2D().Rotation().Yaw,Error);
        Check(TEXT("angled_sprint_release_shot_preserves_cached_heading"),PendingShot&&Error<2.5f);}
        Wait=.75f;break;
    case 130:
        Check(TEXT("angled_sprint_release_shot_launches"),Mode->Referee->ShotInFlight&&!PendingShot);
        SprintOff();TestDigitalMoveIntent=false;Wait=.1f;break;
    case 131:
        BeginLooseBufferedShot(.55f,FVector(320,35,0));Check(TEXT("buffer_050_starts"),ShotBufferActive);Wait=.5f;break;
    case 132:
        {const float Age=Now-ShotBufferStarted;UE_LOG(LogTemp,Display,TEXT("BUFFER_REACQUIRE_050 age=%f active=%d"),Age,ShotBufferActive?1:0);Check(TEXT("buffer_survives_050_before_contact"),ShotBufferActive&&!PendingShot&&Age>.45f&&Age<.7f);PutBallAtNearestFoot();}Wait=.08f;break;
    case 133:
        Check(TEXT("buffer_commits_after_050_recontact"),!ShotBufferActive&&PendingShot);Wait=.75f;break;
    case 134:
        Check(TEXT("buffer_050_launches"),Mode->Referee->ShotInFlight&&!PendingShot);Wait=.1f;break;
    case 135:
        BeginLooseBufferedShot(.7f,FVector(330,-40,0));Check(TEXT("buffer_100_starts"),ShotBufferActive);Wait=1.f;break;
    case 136:
        {const float Age=Now-ShotBufferStarted;UE_LOG(LogTemp,Display,TEXT("BUFFER_REACQUIRE_100 age=%f active=%d"),Age,ShotBufferActive?1:0);Check(TEXT("buffer_survives_100_before_contact"),ShotBufferActive&&!PendingShot&&Age>.9f&&Age<1.15f);PutBallAtNearestFoot();}Wait=.08f;break;
    case 137:
        Check(TEXT("buffer_commits_after_100_recontact"),!ShotBufferActive&&PendingShot);Wait=.75f;break;
    case 138:
        Check(TEXT("buffer_100_launches"),Mode->Referee->ShotInFlight&&!PendingShot);Wait=.1f;break;
    case 139:
        BeginLooseBufferedShot(.85f,FVector(340,45,0));Check(TEXT("buffer_130_starts"),ShotBufferActive);Wait=1.3f;break;
    case 140:
        {const float Age=Now-ShotBufferStarted;UE_LOG(LogTemp,Display,TEXT("BUFFER_REACQUIRE_130 age=%f active=%d"),Age,ShotBufferActive?1:0);Check(TEXT("buffer_survives_130_before_contact"),ShotBufferActive&&!PendingShot&&Age>1.2f&&Age<1.39f);PutBallAtNearestFoot();}Wait=.08f;break;
    case 141:
        // Power .85 is an under-bar shot: a normal kick, which launches once the foot reaches the ball.
        Check(TEXT("buffer_commits_after_130_recontact"),!ShotBufferActive&&(PendingShot||Mode->Referee->ShotInFlight));Wait=.75f;break;
    case 142:
        Check(TEXT("buffer_130_launches"),Mode->Referee->ShotInFlight&&!PendingShot);Wait=.1f;break;
    case 143:
        ResetPlayer();Mode->ResetBall();Mode->Referee->LastShot=-10.f;SprintOn();MoveForward=0;MoveRight=0;Mode->Possession->SprintDribbleTouchCount=0;Mode->Possession->DribbleDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now+.3f;Mode->Possession->SprintNextTouchAt=0.f;
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(765,0,0);Move->LastMoveInputDirection=FVector::ForwardVector;Move->TurnSkidRemaining=0;
        // Measure from the pose the dribble will see, not the previous stage's kick follow-through still in the sockets.
        // That stale foot (and the runner's first frame of movement) left the first contact distance anywhere between
        // 43 and 54 cm against the 52 cm released-touch reach, so at a coarse step the touch slipped a frame past the
        // check. 43 cm ahead of the real foot is the geometry the check had at 140 fps; nearer, the ball meets the
        // 55 cm capsule and stops the runner.
        Avatar->GetMesh()->TickAnimation(0.f,false);Avatar->GetMesh()->RefreshBoneTransforms();
        const FVector Foot=Avatar->GetMesh()->GetSocketLocation(TEXT("foot_l"));const float BallZ=Mode->Ball->GetComponentLocation().Z;Mode->Ball->SetWorldLocation(FVector(Foot.X+43.f,Foot.Y,BallZ),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector(765,0,0));StartCharge();}
        Check(TEXT("rapid_touch_shot_charge_starts_before_recontact"),Charging);Forward(-1);Wait=.14f;break;
    case 144:
        {const int32 Touches=Mode->Possession->SprintDribbleTouchCount;UE_LOG(LogTemp,Display,TEXT("RAPID_TOUCH_SHOT touches=%d release=%s pending_touch=%d charging=%d"),Touches,*Mode->Possession->SprintReleaseDirection.ToString(),Mode->Possession->SprintKickPending?1:0,Charging?1:0);
        Check(TEXT("rapid_touch_occurs_while_shot_is_charging"),Charging&&Touches>=1&&!Mode->Possession->SprintReleaseDirection.IsNearlyZero());
        ReleaseCharge();Forward(0);Check(TEXT("rapid_touch_shot_command_survives_release"),PendingShot||ShotBufferActive);if(ShotBufferActive)PutBallAtNearestFoot();}
        Wait=.08f;break;
    case 145:
        Check(TEXT("rapid_touch_buffer_commits_on_next_contact"),PendingShot||Mode->Referee->ShotInFlight);Wait=.75f;break;
    case 146:
        Check(TEXT("rapid_sprint_touch_to_shot_launches_cleanly"),Mode->Referee->ShotInFlight&&!PendingShot&&Mode->Possession->SprintReleaseDirection.IsNearlyZero()&&!Mode->Possession->SprintKickPending);
        SprintOff();Forward(0);Wait=.1f;break;
    case 147:
        ResetPlayer();Mode->ResetBall();Mode->Referee->LastShot=-10.f;SprintOn();MoveForward=0;MoveRight=0;Mode->Possession->SprintDribbleTouchCount=0;Avatar->SetActorRotation(FRotator::ZeroRotator);
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(765,0,0);Move->LastMoveInputDirection=FVector::ForwardVector;Move->TurnSkidRemaining=0;
        const float BallZ=Mode->Ball->GetComponentLocation().Z;Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now+.25f;Mode->Possession->SprintKickPending=true;Mode->Possession->SprintContactUntil=Now+.09f;Mode->Possession->SprintNextTouchAt=Now+1.f;
        Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(460,0,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);Mode->Dribble(Avatar,.016f);}
        Check(TEXT("hard_loss_during_pending_contact_clears_all_recovery"),Mode->Possession->SprintReleaseDirection.IsNearlyZero()&&!Mode->Possession->SprintKickPending&&Mode->Possession->SprintContactUntil==0.f);
        {const float BallZ=Mode->Ball->GetComponentLocation().Z;Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(0,300,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector::ZeroVector);}
        Wait=.18f;break;
    case 148:
        {const FVector Gap=(Mode->Ball->GetComponentLocation()-Avatar->GetActorLocation()).GetSafeNormal2D();const FVector Facing=Avatar->GetActorForwardVector().GetSafeNormal2D();
        UE_LOG(LogTemp,Display,TEXT("HARD_LOSS_REENTRY release=%s pending=%d yaw=%f facing_ball_dot=%f touches=%d"),*Mode->Possession->SprintReleaseDirection.ToString(),Mode->Possession->SprintKickPending?1:0,Avatar->GetActorRotation().Yaw,FVector::DotProduct(Facing,Gap),Mode->Possession->SprintDribbleTouchCount);
        Check(TEXT("hard_loss_reentry_does_not_reactivate_old_recovery"),Mode->Possession->SprintReleaseDirection.IsNearlyZero()&&!Mode->Possession->SprintKickPending&&Mode->Possession->SprintDribbleTouchCount==0&&FMath::Abs(Avatar->GetActorRotation().Yaw)<5.f&&FVector::DotProduct(Facing,Gap)<.5f);}
        SprintOff();Wait=.1f;break;
    case 149:
        ResetPlayer();Mode->ResetBall();Mode->Referee->LastShot=-10.f;SprintOn();MoveForward=0;MoveRight=0;
        {const float BallZ=Mode->Ball->GetComponentLocation().Z;Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(125,0,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector::ZeroVector);
        Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now+.12f;StartCharge();
        Check(TEXT("hard_loss_during_charge_starts_from_valid_possession"),Charging&&ShotChargeArmed);
        Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(470,0,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector(900,0,0));Mode->Dribble(Avatar,.016f);}
        Wait=1.05f;break;
    case 150:
        Check(TEXT("hard_loss_during_charge_invalidates_recovery_context"),!Mode->IsRecoverableSprintTouch(Avatar)&&Mode->Possession->SprintReleaseDirection.IsNearlyZero());
        ReleaseCharge();
        UE_LOG(LogTemp,Display,TEXT("HARD_LOSS_CHARGE_RELEASE buffer=%d pending=%d charging=%d gap=%f"),ShotBufferActive?1:0,PendingShot?1:0,Charging?1:0,FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation()));
        Check(TEXT("hard_loss_during_charge_does_not_create_fresh_buffer"),!ShotBufferActive&&!PendingShot&&!Charging);
        SprintOff();Wait=.1f;break;
    case 151:
        ResetPlayer();Mode->ResetBall();Mode->Referee->LastShot=-10.f;SprintOn();MoveForward=0;MoveRight=0;Avatar->SetActorRotation(FRotator::ZeroRotator);
        NaturalBufferCommitAge=-1.f;NaturalBufferMinFoot=MAX_flt;NaturalBufferWasActive=false;
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(765,0,0);Move->LastMoveInputDirection=FVector::ForwardVector;Move->TurnSkidRemaining=0;
        const float BallZ=Mode->Ball->GetComponentLocation().Z;Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now+.18f;Mode->Possession->SprintKickPending=false;Mode->Possession->SprintContactUntil=0.f;Mode->Possession->SprintNextTouchAt=Now+1.f;
        Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(260,45,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector(780,0,0));StartCharge();ChargeStarted=Now-ErlingShot::HoldSecondsFromPower(.65f);ReleaseCharge();NaturalBufferWasActive=ShotBufferActive;}
        Check(TEXT("natural_chase_buffer_starts_without_forced_contact"),ShotBufferActive&&!PendingShot);Wait=1.35f;break;
    case 152:
        UE_LOG(LogTemp,Display,TEXT("NATURAL_BUFFER_RECONTACT commit_age=%f min_foot=%f active=%d pending=%d in_flight=%d gap=%f"),NaturalBufferCommitAge,NaturalBufferMinFoot,ShotBufferActive?1:0,PendingShot?1:0,Mode->Referee->ShotInFlight?1:0,FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation()));
        Check(TEXT("natural_chase_recontacts_before_buffer_timeout"),NaturalBufferCommitAge>0.f&&NaturalBufferCommitAge<ShotBufferWindow&&NaturalBufferMinFoot<=72.f&&!ShotBufferActive);
        Check(TEXT("natural_chase_buffer_commits_or_launches_shot"),PendingShot||Mode->Referee->ShotInFlight);
        Wait=.7f;break;
    case 153:
        Check(TEXT("natural_chase_buffered_shot_launches_cleanly"),Mode->Referee->ShotInFlight&&!PendingShot&&Mode->Possession->SprintReleaseDirection.IsNearlyZero()&&!Mode->Possession->SprintKickPending);
        SprintOff();Wait=.1f;break;
    case 154:
        ResetPlayer();Mode->ResetBall();Mode->Referee->LastShot=-10.f;SprintOn();MoveForward=0;MoveRight=0;Mode->Possession->SprintDribbleTouchCount=0;
        {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->Velocity=FVector(590,0,0);Move->LastMoveInputDirection=FVector::ForwardVector;Move->TurnSkidRemaining=0;
        const float BallZ=Mode->Ball->GetComponentLocation().Z;Mode->Possession->BallStopRequested=true;Mode->Possession->BallStopStarted=Now-.1f;Mode->Possession->HadControlInput=false;
        Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now+.2f;Mode->Possession->SprintKickPending=true;Mode->Possession->SprintContactUntil=Now-.01f;Mode->Possession->SprintNextTouchAt=Now+1.f;
        Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(300,0,BallZ-Avatar->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector(780,0,0));Mode->Dribble(Avatar,.016f);}
        UE_LOG(LogTemp,Display,TEXT("STOP_STALE_PENDING_CLEAN release=%s pending=%d stop=%d gap=%f touches=%d"),*Mode->Possession->SprintReleaseDirection.ToString(),Mode->Possession->SprintKickPending?1:0,Mode->Possession->BallStopRequested?1:0,FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation()),Mode->Possession->SprintDribbleTouchCount);
        Check(TEXT("sprint_stop_remote_pending_contact_is_cancelled"),Mode->Possession->SprintReleaseDirection.IsNearlyZero()&&!Mode->Possession->SprintKickPending&&Mode->Possession->SprintContactUntil==0.f&&Mode->Possession->SprintDribbleTouchCount==0);
        Forward(1);Wait=.12f;break;
    case 155:
        UE_LOG(LogTemp,Display,TEXT("STOP_STALE_PENDING_RESUME release=%s pending=%d touches=%d ball_v=%s"),*Mode->Possession->SprintReleaseDirection.ToString(),Mode->Possession->SprintKickPending?1:0,Mode->Possession->SprintDribbleTouchCount,*Mode->Ball->GetPhysicsLinearVelocity().ToString());
        Check(TEXT("sprint_stop_resume_does_not_resurrect_remote_touch"),Mode->Possession->SprintReleaseDirection.IsNearlyZero()&&!Mode->Possession->SprintKickPending&&Mode->Possession->SprintDribbleTouchCount==0);
        Forward(0);SprintOff();Wait=.1f;break;
    case 156:
        ChangeScreen(EScreen::Game);Saved->CameraMode=0;Yaw=0;Pitch=-30;ResetPlayer();Forward(1);
        for(float Step:{1.f/30.f,1.f/60.f,1.f/120.f})
        {
            Mode->ResetBall();Mode->Referee->LastShot=-10.f;Avatar->GetCharacterMovement()->Velocity=FVector(510,0,0);
            const FVector Far=Avatar->GetActorLocation()+FVector(180,0,-74);
            Mode->Ball->SetWorldLocation(Far,false,nullptr,ETeleportType::TeleportPhysics);
            Mode->Dribble(Avatar,Step);
            Check(*FString::Printf(TEXT("loose_ball_no_magnet_%dfps"),FMath::RoundToInt(1.f/Step)),Mode->Ball->GetPhysicsLinearVelocity().Size2D()<.01f&&FVector::Dist2D(Far,Mode->Ball->GetComponentLocation())<.01f&&!Mode->Possession->PossessionActive);
            Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now-.2f;Mode->Possession->PossessionActive=true;
            const FVector Roll(610,80,0);Mode->Ball->SetPhysicsLinearVelocity(Roll);SprintOff();Mode->Dribble(Avatar,Step);
            Check(*FString::Printf(TEXT("sprint_to_run_no_recall_%dfps"),FMath::RoundToInt(1.f/Step)),Mode->Ball->GetPhysicsLinearVelocity().Equals(Roll,.01f)&&FVector::Dist2D(Far,Mode->Ball->GetComponentLocation())<.01f&&!Mode->Possession->PossessionActive);
        }
        ResetPlayer();Mode->ResetBall();Mode->Referee->LastShot=-10.f;SprintOff();
        ContactTestAnchor=Avatar->GetActorLocation()+FVector(350,0,-74);
        Mode->Ball->SetWorldLocation(ContactTestAnchor,false,nullptr,ETeleportType::TeleportPhysics);
        ContactTestAcquired=false;ContactTestSamples=0;ContactTestMaxFreeDrift=0;ContactTestMinFoot=MAX_flt;
        Forward(1);Wait=1.6f;break;
    case 157:
        UE_LOG(LogTemp,Display,TEXT("LOOSE_RECEIVE free_drift=%f samples=%d min_foot=%f acquired=%d"),ContactTestMaxFreeDrift,ContactTestSamples,ContactTestMinFoot,ContactTestAcquired);
        Check(TEXT("approach_stationary_ball_stays_put_before_contact"),ContactTestSamples>5&&ContactTestMaxFreeDrift<2.f);
        Check(TEXT("approach_acquires_at_foot_and_runs_normally"),ContactTestAcquired&&ContactTestMinFoot<=55.f&&Mode->Possession->PossessionActive&&Avatar->GetVelocity().Size2D()>400.f);
        Forward(0);Wait=.1f;break;
    case 158:
        ResetPlayer();Mode->ResetBall();Mode->Referee->LastShot=-10.f;SprintOn();Forward(1);
        Avatar->GetCharacterMovement()->Velocity=FVector(765,0,0);
        Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(210,0,-74),false,nullptr,ETeleportType::TeleportPhysics);
        Mode->Ball->SetPhysicsLinearVelocity(FVector(850,0,0));Mode->Ball->SetLinearDamping(.08f);
        Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now+.12f;Mode->Possession->PossessionActive=false;
        SprintOff();ContactTestAcquired=false;ContactTestSamples=0;ContactTestMinForwardSpeed=MAX_flt;ContactTestMinFoot=MAX_flt;
        Wait=3.0f;break;
    case 159:
        UE_LOG(LogTemp,Display,TEXT("SPRINT_RUN_RECONTACT min_vx=%f samples=%d min_foot=%f acquired=%d gap=%f"),ContactTestMinForwardSpeed,ContactTestSamples,ContactTestMinFoot,ContactTestAcquired,FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation()));
        Check(TEXT("sprint_to_run_ball_never_reverses_before_contact"),ContactTestSamples>5&&ContactTestMinForwardSpeed>=-.5f);
        Check(TEXT("sprint_to_run_player_catches_then_carries"),ContactTestAcquired&&ContactTestMinFoot<=55.f&&Mode->Possession->PossessionActive&&!Sprint&&Avatar->GetVelocity().Size2D()>400.f);
        Forward(0);Wait=.1f;break;
    case 160:
        ResetPlayer();Avatar->SetActorLocation(FVector(2300,500,100));Yaw=0;Pitch=-40;CameraRig->CameraPivotInitialized=false;Wait=.6f;break;
    case 161:
        Screenshot(TEXT("Goal_Roof_Positive"));Wait=.2f;break;
    case 162:
        ResetPlayer();Avatar->SetActorLocation(FVector(-2300,500,100));Yaw=180;Pitch=-40;CameraRig->CameraPivotInitialized=false;Wait=.6f;break;
    case 163:
        Screenshot(TEXT("Goal_Roof_Negative"));Wait=.2f;break;
    case 164:
    case 166:
    case 168:
        ChangeScreen(EScreen::Game);Yaw=0;ResetPlayer();Mode->ResetBall();Mode->Referee->LastShot=-10.f;
        SprintOn();Avatar->GetCharacterMovement()->Velocity=FVector(765,0,0);
        TurnStart=Avatar->GetActorLocation();TurnBegin=Now;TurnAcquired=false;TurnMaxSide=0;TurnFreeSide=0;TurnFreeMinX=MAX_flt;TurnReverseTime=-1;
        Mode->Ball->SetWorldLocation(TurnStart+FVector(210,0,-74),false,nullptr,ETeleportType::TeleportPhysics);
        Mode->Ball->SetPhysicsLinearVelocity(FVector(850,0,0));Mode->Ball->SetLinearDamping(.08f);
        Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now+.12f;Mode->Possession->PossessionActive=false;
        if(TestStage_Latest!=168)SprintOff();
        Forward(TestStage_Latest==164?0:-1);Right(TestStage_Latest==164?1:0);Wait=2.f;break;
    case 165:
    case 167:
    case 169:
        UE_LOG(LogTemp,Display,TEXT("RELEASE_TURN stage=%d contact=%d free_side=%f free_min_x=%f reverse_time=%f max_side=%f gap=%f"),TestStage_Latest,TurnAcquired,TurnFreeSide,TurnFreeMinX,TurnReverseTime,TurnMaxSide,FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation()));
        Check(*FString::Printf(TEXT("release_turn_%d_physically_recovers"),TestStage_Latest),TurnAcquired&&FVector::Dist2D(Mode->Ball->GetComponentLocation(),Avatar->GetActorLocation())<240.f);
        Check(*FString::Printf(TEXT("release_turn_%d_free_ball_keeps_momentum"),TestStage_Latest),TurnFreeSide<25.f&&TurnFreeMinX>=-.5f);
        // Allow natural foot-phase variation at 30/60/120 Hz, while requiring
        // a substantial reduction from the reproduced 465 cm pre-fix arc.
        if(TestStage_Latest==169)Check(TEXT("sprint_reverse_is_compact_after_recontact"),TurnReverseTime>0&&TurnReverseTime<1.45f&&TurnMaxSide<280.f);
        Forward(0);Right(0);SprintOff();Wait=.1f;break;
    case 170:
        ChangeScreen(EScreen::Game);Yaw=0;ResetPlayer();Mode->ResetBall();Mode->Referee->LastShot=-10.f;
        MoveForward=0;MoveRight=0;SprintOn();PutBallAtNearestFoot();Forward(1);Wait=1.f;break;
    case 171:
        Forward(0);Right(1);Wait=1.f;break;
    case 172:
        UE_LOG(LogTemp,Display,TEXT("FACING right yaw=%f dribble=%f speed=%f possession=%d stopped=%d stop=%d rootyaw=%f"),Avatar->GetActorRotation().Yaw,Mode->Possession->DribbleDirection.Rotation().Yaw,Avatar->GetVelocity().Size2D(),Mode->Possession->PossessionActive,Mode->Possession->BallStopped,Mode->Possession->BallStopRequested,Avatar->GetMesh()->GetSocketRotation(TEXT("root")).Yaw);
        Check(TEXT("sprint_right_turn_faces_travel"),FVector::DotProduct(Avatar->GetActorForwardVector(),Avatar->GetVelocity().GetSafeNormal2D())>.85f);
        Forward(-1);Right(0);Wait=1.f;break;
    case 173:
        UE_LOG(LogTemp,Display,TEXT("FACING reverse yaw=%f dribble=%f speed=%f possession=%d stopped=%d stop=%d rootyaw=%f"),Avatar->GetActorRotation().Yaw,Mode->Possession->DribbleDirection.Rotation().Yaw,Avatar->GetVelocity().Size2D(),Mode->Possession->PossessionActive,Mode->Possession->BallStopped,Mode->Possession->BallStopRequested,Avatar->GetMesh()->GetSocketRotation(TEXT("root")).Yaw);
        Check(TEXT("sprint_reverse_turn_faces_travel"),FVector::DotProduct(Avatar->GetActorForwardVector(),Avatar->GetVelocity().GetSafeNormal2D())>.85f);
        Forward(0);Right(0);Wait=.1f;break;
    case 174:
        ResetPlayer();Mode->ResetBall();Mode->Referee->LastShot=-10.f;MoveForward=0;MoveRight=0;SprintOn();
        Mode->Ball->SetWorldLocation(Avatar->GetActorLocation()+FVector(-55,45,-74),false,nullptr,ETeleportType::TeleportPhysics);
        Mode->Possession->SprintReleaseDirection=FVector::ForwardVector;Mode->Possession->SprintReleaseUntil=Now+.5f;Mode->Possession->PossessionActive=false;
        Wait=.15f;break;
    case 175:
        Check(TEXT("close_sprint_recovery_does_not_freeze_body_yaw"),FMath::Abs(Avatar->GetActorRotation().Yaw)>20.f);
        SprintOff();Wait=.1f;break;
    case 176:
    {
        Mode->ResetBall();Mode->Referee->ShotInFlight=true;
        for(float Sign:{-1.f,1.f})
        {
            CameraRig->PitchShotSeen=-100.f;CameraRig->PitchShotHoldRemaining=0.f;CameraRig->PitchShotOffset=FVector::ZeroVector;Mode->Referee->LastShot=Now;Mode->Referee->Scored=false;Mode->Referee->BallHidden=false;
            Mode->Ball->SetWorldLocation(FVector(0,0,100),false,nullptr,ETeleportType::TeleportPhysics);
            Mode->Ball->SetPhysicsLinearVelocity(FVector(Sign*1600,0,200));
            const FVector Cam(0,1500,1150),Normal(0,-280,170);
            const FVector Start=CameraRig->UpdatePitchShotTarget(1.f/60,Cam,Normal,68);
            Check(Sign>0?TEXT("pitch_camera_tracks_offscreen_right_goal"):TEXT("pitch_camera_tracks_offscreen_left_goal"),CameraRig->PitchShotTracking&&Sign*(Start.X-Normal.X)>0.f&&(Start-Normal).Size()<100.f);
            for(int32 I=0;I<60;I++)CameraRig->UpdatePitchShotTarget(1.f/60,Cam,Normal,68);
            const float BeforeReturn=CameraRig->PitchShotOffset.Size();
            if(Sign>0)Mode->Referee->Scored=true;else Mode->Referee->BallHidden=true;
            CameraRig->UpdatePitchShotTarget(1.f/60,Cam,Normal,68);
            Check(Sign>0?TEXT("pitch_camera_goal_holds_before_return"):TEXT("pitch_camera_miss_holds_before_return"),!CameraRig->PitchShotTracking&&CameraRig->PitchShotHoldRemaining>.5f&&CameraRig->PitchShotOffset.Size()>BeforeReturn*.95f);
            for(int32 I=0;I<300;I++)CameraRig->UpdatePitchShotTarget(1.f/60,Cam,Normal,68);
            Check(TEXT("pitch_camera_return_settles"),CameraRig->PitchShotOffset.Size()<1.f);
        }
        Mode->Referee->Scored=false;Mode->Referee->BallHidden=false;CameraRig->PitchShotSeen=-100.f;CameraRig->PitchShotHoldRemaining=0.f;CameraRig->PitchShotOffset=FVector::ZeroVector;
        Mode->Ball->SetWorldLocation(FVector(2400,0,100),false,nullptr,ETeleportType::TeleportPhysics);
        Mode->Ball->SetPhysicsLinearVelocity(FVector(1600,0,100));
        const FVector Normal(2400,-280,170);
        Check(TEXT("pitch_camera_visible_goal_keeps_normal_view"),CameraRig->UpdatePitchShotTarget(1.f/60,FVector(2400,1500,1150),Normal,68).Equals(Normal)&&!CameraRig->PitchShotTracking);
        Mode->ResetBall();Wait=.1f;break;
    }
    case 177:
    {
        if(FParse::Param(FCommandLine::Get(),TEXT("FinishedBallsOnly")))ChangeScreen(EScreen::Game);
        Mode->ResetBall();auto* GoalBall=Mode->Ball;
        GoalBall->SetWorldLocation(FVector(2880,0,24),false,nullptr,ETeleportType::TeleportPhysics);
        Mode->Referee->Scored=true;Mode->ResetBall();GoalBall=Mode->FinishedBalls.Last();
        Check(TEXT("scored_ball_remains_visible_in_goal_after_reset"),Mode->Ball!=GoalBall&&GoalBall->IsVisible()&&GoalBall->IsSimulatingPhysics()&&GoalBall->GetComponentLocation().Equals(FVector(2880,0,24),.1f));
        auto* MissBall=Mode->Ball;MissBall->SetWorldLocation(FVector(2850,900,24),false,nullptr,ETeleportType::TeleportPhysics);
        Mode->HideMiss();
        Check(TEXT("missed_ball_stays_visible_and_physical"),MissBall->IsVisible()&&MissBall->IsSimulatingPhysics());
        Mode->ResetBall();MissBall=Mode->FinishedBalls.Last();
        Check(TEXT("missed_ball_retained_with_fresh_playable_ball"),Mode->Ball!=MissBall&&MissBall->IsVisible()&&MissBall->GetComponentLocation().Equals(FVector(2850,900,24),.1f)&&!Mode->Referee->BallHidden&&!Mode->Referee->Scored&&Mode->Ball->IsSimulatingPhysics());
        const FVector ActiveVelocity(100,200,0);Mode->Ball->SetPhysicsLinearVelocity(ActiveVelocity);
        MissBall->SetPhysicsLinearVelocity(FVector(500,0,0));
        auto* Net=Mode->Box(FVector(10000,0,0),FVector(1),FLinearColor::White,false);Net->ComponentTags.Add(TEXT("GoalNet"));
        Mode->NetHit(MissBall,nullptr,Net,FVector::ZeroVector,FHitResult());
        Check(TEXT("old_ball_net_contact_does_not_stop_active_ball"),Mode->Ball->GetPhysicsLinearVelocity().Equals(ActiveVelocity,.1f)&&MissBall->GetPhysicsLinearVelocity().Size2D()<.1f);
        Net->GetOwner()->Destroy();
        EvictedFinishedBalls.Empty();
        bool OldestDestroyed=true,NewestKeptInOrder=true;
        TArray<TWeakObjectPtr<UStaticMeshComponent>> CreatedBalls;
        for(int32 I=0;I<ErlingBall::MaxFinishedBalls+3;++I)
        {
            AActor* Oldest=Mode->FinishedBalls.Num()==ErlingBall::MaxFinishedBalls?Mode->FinishedBalls[0]->GetOwner():nullptr;
            if(Oldest)EvictedFinishedBalls.Add(Oldest);
            Mode->Referee->ShotInFlight=true;Mode->ResetBall();
            if(Oldest)OldestDestroyed&=!IsValid(Oldest)||Oldest->IsActorBeingDestroyed();
            CreatedBalls.Add(Mode->FinishedBalls.Last());
        }
        for(int32 I=0;I<Mode->FinishedBalls.Num();++I)
            NewestKeptInOrder&=Mode->FinishedBalls[I]==CreatedBalls[CreatedBalls.Num()-ErlingBall::MaxFinishedBalls+I].Get();
        Check(TEXT("finished_balls_are_capped"),Mode->FinishedBalls.Num()==ErlingBall::MaxFinishedBalls&&Mode->FinishedBalls.Last()->IsVisible());
        Check(TEXT("finished_balls_destroy_oldest_actors"),OldestDestroyed);
        Check(TEXT("finished_balls_keep_newest_five_in_order"),NewestKeptInOrder);
        Mode->ResetBall();Wait=.1f;break;
    }
    case 178:
    {
        bool EvictedGone=true;
        for(const auto& Oldest:EvictedFinishedBalls)EvictedGone&=!Oldest.IsValid();
        TArray<AActor*> MeshActors;UGameplayStatics::GetAllActorsOfClass(this,AStaticMeshActor::StaticClass(),MeshActors);
        int32 WorldBalls=0;
        for(AActor* Actor:MeshActors)
        {
            const auto* Mesh=CastChecked<AStaticMeshActor>(Actor)->GetStaticMeshComponent();
            if(Mesh->GetStaticMesh()==Mode->Ball->GetStaticMesh()&&Mesh->GetComponentScale().Equals(Mode->Ball->GetComponentScale(),.0001f))++WorldBalls;
        }
        UE_LOG(LogTemp,Display,TEXT("FINISHED_BALLS_WORLD total=%d retained=%d evicted=%d"),WorldBalls,Mode->FinishedBalls.Num(),EvictedFinishedBalls.Num());
        Check(TEXT("finished_ball_actors_gone_next_frame"),EvictedGone);
        Check(TEXT("world_has_five_finished_balls_plus_live_ball"),WorldBalls==ErlingBall::MaxFinishedBalls+1);
        Mode->ResetBall();CameraRig->PitchViewInitialized=false;CameraRig->PitchShotTracking=false;CameraRig->PitchShotHoldRemaining=0.f;
        const FVector Start(100,200,100),Moved(1100,-600,100);
        CameraRig->UpdatePitchViewCenter(1.f/60,Start);Mode->Referee->ShotInFlight=true;Mode->Referee->LastShot=Now;
        for(int32 I=0;I<60;I++)CameraRig->UpdatePitchViewCenter(1.f/60,Moved);
        Check(TEXT("pitch_shot_anchor_ignores_player_movement"),CameraRig->PitchViewCenter.Equals(Start,.01f));
        Mode->Referee->Scored=true;CameraRig->PitchShotHoldRemaining=1.f;
        Check(TEXT("pitch_goal_hold_anchor_ignores_player_movement"),CameraRig->UpdatePitchViewCenter(1.f/60,Moved).Equals(Start,.01f));
        CameraRig->PitchShotHoldRemaining=0.f;const FVector First=CameraRig->UpdatePitchViewCenter(1.f/60,Moved);
        Check(TEXT("pitch_anchor_returns_without_snap"),!First.Equals(Start)&&(First-Start).Size()<100.f&&(First-Moved).Size()>100.f);
        for(int32 I=0;I<240;I++)CameraRig->UpdatePitchViewCenter(1.f/60,Moved);
        Check(TEXT("pitch_anchor_return_reaches_current_player"),CameraRig->PitchViewCenter.Equals(Moved,.1f));
        Mode->ResetBall();CameraRig->PitchViewInitialized=false;Wait=.1f;break;
    }
    case 179:case 180:case 181:case 182:case 183:case 184:case 185:case 186:case 187:
    {
        // Full and half gamepad stick under several camera yaws and the pitch camera: the observed velocity must
        // follow GetMoveIntentWorld() (read by dribble/facing/aim), never a doubled or camera-rotated copy of it.
        if(TestStage_Latest==179){GamepadMoveRestoreCameraMode=Saved->CameraMode;GamepadMoveRestoreYaw=Yaw;ChangeScreen(EScreen::Game);}
        else
        {
            const int32 Case=TestStage_Latest-180,Pose=Case/2;const bool Half=Case%2==1;
            FVector Velocity=Avatar->GetVelocity();Velocity.Z=0;const FVector Intent=GetMoveIntentWorld();
            const float Dot=FVector::DotProduct(Velocity.GetSafeNormal2D(),Intent.GetSafeNormal2D());
            const float Angle=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Dot,-1.f,1.f)));
            UE_LOG(LogTemp,Display,TEXT("GAMEPAD_MOVE pose=%s scale=%.1f camera=%d yaw=%f intent=%s velocity=%s angle=%f"),GamepadMoveNames[Pose],Half?.5f:1.f,Saved->CameraMode,Yaw,*Intent.ToString(),*Velocity.ToString(),Angle);
            Check(*FString::Printf(TEXT("gamepad_move_matches_intent_%s_%s"),GamepadMoveNames[Pose],Half?TEXT("half"):TEXT("full")),!Intent.IsNearlyZero()&&Velocity.Size2D()>1.f&&Angle<5.f);
            if(!Half){GamepadMoveFullSpeed=Velocity.Size2D();GamepadMoveFullIntent=Intent.Size2D();}
            else
            {
                // Free ball, no skid: UErlingMovement::CalcVelocity defers to Super, which caps speed at
                // MaxWalkSpeed*AnalogInputModifier, so the settled speed ratio equals the intent ratio (.5).
                // The band only absorbs sampling jitter; a doubled input saturates near 1, a cancelled one gives 0.
                const float Ratio=GamepadMoveFullSpeed>1.f?Velocity.Size2D()/GamepadMoveFullSpeed:0.f;
                const float Expected=GamepadMoveFullIntent>KINDA_SMALL_NUMBER?Intent.Size2D()/GamepadMoveFullIntent:0.f;
                UE_LOG(LogTemp,Display,TEXT("GAMEPAD_MOVE_SPEED pose=%s full=%f half=%f ratio=%f expected=%f"),GamepadMoveNames[Pose],GamepadMoveFullSpeed,Velocity.Size2D(),Ratio,Expected);
                Check(*FString::Printf(TEXT("gamepad_move_matches_intent_%s_half_speed"),GamepadMoveNames[Pose]),Expected>0.f&&FMath::Abs(Ratio-Expected)<.15f);
            }
        }
        if(TestStage_Latest<187)
        {
            const int32 Case=TestStage_Latest-179,Pose=Case/2;const float Scale=Case%2?.5f:1.f;
            ResetPlayer();Avatar->ConsumeMovementInputVector();SprintOff();Mode->ResetBall();
            Mode->Ball->SetWorldLocation(FVector(1500,1000,22),false,nullptr,ETeleportType::TeleportPhysics);
            {auto* Move=Cast<UErlingMovement>(Avatar->GetCharacterMovement());Move->SetMovementMode(MOVE_Walking);Move->LastMoveInputDirection=FVector::ZeroVector;Move->TurnSkidRemaining=0;}
            MoveForward=0;MoveRight=0;SmoothedGamepadMoveInput=FVector::ZeroVector;bUsingGamepadInput=true;TestDigitalMoveIntent=false;
            Saved->CameraMode=GamepadMoveCameraModes[Pose];Yaw=GamepadMoveYaws[Pose];
            Forward(GamepadMoveForward[Pose]*Scale);Right(GamepadMoveRight[Pose]*Scale);Wait=.8f;
        }
        else
        {
            MoveForward=0;MoveRight=0;SmoothedGamepadMoveInput=FVector::ZeroVector;bUsingGamepadInput=false;
            Saved->CameraMode=GamepadMoveRestoreCameraMode;Yaw=GamepadMoveRestoreYaw;ResetPlayer();Avatar->ConsumeMovementInputVector();Wait=.1f;
        }
        break;
    }
    case 188:case 189:
    {
        // Esc/B/Start (PauseToggle) out of Settings must persist slider/camera/quality changes without "Save and return".
        // A baseline of different values is written first and the slot is read back from disk after leaving, so a
        // change that only lives in the in-memory Saved object reads back as the stale baseline and fails.
        const bool ToPause=TestStage_Latest==189;
        if(TestStage_Latest==188)
        {
            SettingsLeaveVolume=Saved->Volume;SettingsLeaveEffects=Saved->EffectsVolume;SettingsLeaveSensitivity=Saved->Sensitivity;
            SettingsLeaveCamera=Saved->CameraMode;SettingsLeaveQuality=Saved->Quality;
            SettingsLeaveTestSlot=FCString::Strcmp(ProfileSlot(),TEXT("ErlingProfile_Test"))==0;
            Check(TEXT("settings_leave_uses_test_slot"),SettingsLeaveTestSlot);
        }
        if(SettingsLeaveTestSlot)
        {
            Saved->Volume=.11f;Saved->EffectsVolume=.22f;Saved->Sensitivity=.8f;Saved->CameraMode=0;Saved->Quality=1;
            UGameplayStatics::SaveGameToSlot(Saved,ProfileSlot(),0);
            Saved->Volume=.33f;Saved->EffectsVolume=.55f;Saved->Sensitivity=1.4f;Saved->CameraMode=2;Saved->Quality=3;
            if(ToPause)ChangeScreen(EScreen::Pause);
            SettingsReturn=ToPause?EScreen::Pause:EScreen::Main;ChangeScreen(EScreen::Settings);
            Check(ToPause?TEXT("settings_leave_pause_entered_settings"):TEXT("settings_leave_main_entered_settings"),Screen==EScreen::Settings);
            PauseToggle();
            Check(ToPause?TEXT("settings_leave_returns_to_pause"):TEXT("settings_leave_returns_to_main"),Screen==SettingsReturn);
            const auto Loaded=Cast<UFootballSave>(UGameplayStatics::LoadGameFromSlot(ProfileSlot(),0));
            UE_LOG(LogTemp,Display,TEXT("SETTINGS_LEAVE to=%s loaded=%d volume=%f effects=%f sensitivity=%f camera=%d quality=%d"),ToPause?TEXT("pause"):TEXT("main"),Loaded?1:0,Loaded?Loaded->Volume:-1.f,Loaded?Loaded->EffectsVolume:-1.f,Loaded?Loaded->Sensitivity:-1.f,Loaded?Loaded->CameraMode:-99,Loaded?Loaded->Quality:-99);
            Check(ToPause?TEXT("settings_saved_on_leave_to_pause"):TEXT("settings_saved_on_leave_via_escape"),Loaded&&FMath::IsNearlyEqual(Loaded->Volume,.33f,1.e-4f)&&FMath::IsNearlyEqual(Loaded->EffectsVolume,.55f,1.e-4f)&&FMath::IsNearlyEqual(Loaded->Sensitivity,1.4f,1.e-4f)&&Loaded->CameraMode==2&&Loaded->Quality==3);
        }
        if(ToPause)
        {
            Saved->Volume=SettingsLeaveVolume;Saved->EffectsVolume=SettingsLeaveEffects;Saved->Sensitivity=SettingsLeaveSensitivity;
            Saved->CameraMode=SettingsLeaveCamera;Saved->Quality=SettingsLeaveQuality;
            if(SettingsLeaveTestSlot)UGameplayStatics::SaveGameToSlot(Saved,ProfileSlot(),0);
            SettingsReturn=EScreen::Main;ChangeScreen(EScreen::Game);ResetPlayer();
        }
        else if(SettingsLeaveTestSlot)ChangeScreen(EScreen::Game);
        Wait=.1f;break;
    }
    case 190:
    {
        // bUseCCD only reaches the Chaos particle through FBodyInstance::SetUseCCD/InitBody/SetSimulatePhysics, so read the
        // game-thread particle flag instead of the BodyInstance field (a field written after SetSimulatePhysics stays CCD-off in Chaos).
        auto ChaosCcd=[](const UStaticMeshComponent* Mesh){const auto Handle=Mesh->BodyInstance.GetPhysicsActor();return Handle&&Handle->GetGameThreadAPI().CCDEnabled();};
        Mode->ResetBall();
        Check(TEXT("live_ball_ccd_enabled_in_chaos"),ChaosCcd(Mode->Ball));
        UStaticMeshComponent* Copy=Mode->BallActor->SpawnFinishedCopy();
        Check(TEXT("finished_ball_copy_spawned"),Copy!=nullptr);
        if(Copy)
        {
            Check(TEXT("finished_ball_copy_ccd_enabled_in_chaos"),ChaosCcd(Copy));
            if(AActor* CopyActor=Copy->GetOwner())CopyActor->Destroy();
        }
        Avatar->CancelBallTrap();ResetPlayer();Wait=.5f;break;
    }
    case 191:
    {
        // Jumping mid-trap must close the gesture; otherwise UpdateAction returns early while airborne and the Kick_* clip resumes after landing.
        TrapCancelResumed=false;Avatar->BallTrapCount=0;
        Avatar->StartBallTrap(TEXT("foot_l"));
        Check(TEXT("trap_gesture_starts_before_jump"),Avatar->BallTrapActive&&Avatar->BallTrapCount==1&&Avatar->CurrentAnimation==TEXT("Kick_Left"));
        Avatar->StartPhysicalJump();
        Check(TEXT("jump_cancels_ball_trap"),Avatar->PhysicalJump&&!Avatar->BallTrapActive&&!Avatar->CurrentAnimation.StartsWith(TEXT("Kick_")));
        Check(TEXT("jump_after_trap_orients_to_movement"),Avatar->GetCharacterMovement()->bOrientRotationToMovement);
        Wait=2.5f;break;
    }
    case 192:
        Check(TEXT("jump_never_resumes_trap_gesture_after_landing"),!TrapCancelResumed&&!Avatar->BallTrapActive);
        Avatar->CancelBallTrap();ResetPlayer();Wait=.5f;break;
    case 193:
    {
        // Turning in place mid-trap must close the gesture too; the trap clip may not resume once the turn finishes.
        TrapCancelResumed=false;Avatar->BallTrapCount=0;
        Avatar->StartBallTrap(TEXT("foot_r"));
        Check(TEXT("trap_gesture_starts_before_turn"),Avatar->BallTrapActive&&Avatar->BallTrapCount==1&&Avatar->CurrentAnimation==TEXT("Kick_Right"));
        Avatar->BeginTurn(90.f);
        Check(TEXT("turn_cancels_ball_trap"),Avatar->TurningInPlace&&!Avatar->BallTrapActive&&!Avatar->CurrentAnimation.StartsWith(TEXT("Kick_")));
        Check(TEXT("turn_after_trap_keeps_turn_orientation_lock"),!Avatar->GetCharacterMovement()->bOrientRotationToMovement);
        Wait=1.2f;break;
    }
    case 194:
        Check(TEXT("turn_never_resumes_trap_gesture_after_turning"),!TrapCancelResumed&&!Avatar->BallTrapActive&&!Avatar->TurningInPlace);
        Avatar->CancelBallTrap();ResetPlayer();Wait=.1f;break;
    case 195:case 196:case 197:case 198:case 199:case 200:case 201:
    {
        // Chaos clamps its step to MaxPhysicsDeltaTime, so below that frame rate the ball's clock falls behind game time and
        // the character outruns it. Roll a free ball for one game second at 60, 24 and 20 FPS and compare the speeds
        // (t.OverrideFPS forces the frame delta; FApp's fixed step cannot be changed mid-run). Even steps switch the frame
        // rate and let it settle, odd steps start the roll, the next even step reads it.
        static float Speed[3];static double StartTime;static FVector StartPosition;static float SavedOverride;
        IConsoleVariable* OverrideFps=IConsoleManager::Get().FindConsoleVariable(TEXT("t.OverrideFPS"));
        if(!OverrideFps){Check(TEXT("override_fps_cvar_available"),false);Wait=.1f;break;}
        const int32 Step=TestStage_Latest-195,Run=Step/2;
        if(Step==0){SavedOverride=OverrideFps->GetFloat();ChangeScreen(EScreen::Game);}
        if(Step>0&&Step%2==0)
        {
            const double Elapsed=Now-StartTime;
            Speed[Run-1]=Elapsed>.5?FVector::Dist2D(Mode->Ball->GetComponentLocation(),StartPosition)/Elapsed:0.f;
            UE_LOG(LogTemp,Display,TEXT("FPS_PHYSICS_CLOCK run=%d frame_dt=%f speed=%f elapsed=%f"),Run-1,FApp::GetDeltaTime(),Speed[Run-1],Elapsed);
        }
        if(Step==6)
        {
            OverrideFps->Set(SavedOverride,ECVF_SetByCode);
            // Integration error at coarse steps costs under 2%; a lagging physics clock costs 20-30%.
            Check(TEXT("ball_physics_clock_matches_game_time_24fps"),Speed[0]>100.f&&FMath::Abs(Speed[1]/Speed[0]-1.f)<.03f);
            Check(TEXT("ball_physics_clock_matches_game_time_20fps"),Speed[0]>100.f&&FMath::Abs(Speed[2]/Speed[0]-1.f)<.03f);
            Mode->ResetBall();ResetPlayer();Wait=.1f;break;
        }
        if(Step%2==0)
        {
            const float Rates[]={60.f,24.f,20.f};
            OverrideFps->Set(Rates[Run],ECVF_SetByCode);
            ResetPlayer();Mode->ResetBall();Mode->Referee->LastShot=-10.f;Wait=.3f;break;
        }
        StartPosition=FVector(0,1200,22);StartTime=Now;
        Mode->Ball->SetWorldLocation(StartPosition,false,nullptr,ETeleportType::TeleportPhysics);
        Mode->Ball->SetPhysicsLinearVelocity(FVector(800,0,0));
        Wait=1.f;break;
    }
    case 202:
        // A match with a score and a finished ball, then Pause -> Main from far off the pitch axis.
        ChangeScreen(EScreen::Game);ResetPlayer();
        Mode->Referee->Goals=3;Mode->Referee->ShotInFlight=true;Mode->ResetBall();
        Check(TEXT("demo_state_setup_has_finished_ball"),Mode->FinishedBalls.Num()>0);
        Avatar->SetActorLocation(FVector(1500,1200,100));
        ChangeScreen(EScreen::Pause);ChangeScreen(EScreen::Main);
        Check(TEXT("far_return_to_menu_recentres_demo_runner"),FMath::Abs(Avatar->GetActorLocation().Y)<1.f&&DemoPhase==0);
        DemoReceivedAfterFarReturn=false;Wait=6.f;break;
    case 203:
    {
        Check(TEXT("demo_receives_ball_after_far_return"),DemoReceivedAfterFarReturn);
        // R / Y in the menu must not reset the ball under the demo.
        const FVector Placed(500,300,ErlingBall::RestHeight);
        Mode->Ball->SetWorldLocation(Placed,false,nullptr,ETeleportType::TeleportPhysics);Mode->Ball->SetPhysicsLinearVelocity(FVector::ZeroVector);
        ResetPressed();
        Check(TEXT("reset_key_ignored_outside_game"),FVector::Dist2D(Mode->Ball->GetComponentLocation(),Placed)<5.f);
        Wait=.1f;break;
    }
    case 204:
        // Play from the menu starts a new match: no score and no finished balls from the previous match or the demo.
        ChangeScreen(EScreen::Game);
        Check(TEXT("new_match_resets_goal_counter"),Mode->Referee->Goals==0);
        Check(TEXT("new_match_clears_finished_balls"),Mode->FinishedBalls.Num()==0);
        Mode->Referee->Goals=2;Wait=.1f;break;
    case 205:
        // Resuming from Pause is the same match.
        ChangeScreen(EScreen::Pause);ChangeScreen(EScreen::Game);
        Check(TEXT("resume_keeps_goal_counter"),Mode->Referee->Goals==2);
        {
            // An idle pad's stick jitter stays inside the dead zone and must not take the input mode from the keyboard.
            auto StickX=[this](float Amount){InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(1),EKeys::Gamepad_LeftX,IE_Axis,Amount,false,0));};
            bUsingGamepadInput=false;StickX(.004f);StickX(-.05f);
            Check(TEXT("pad_stick_noise_keeps_keyboard_mode"),!bUsingGamepadInput);
            StickX(.6f);Check(TEXT("pad_stick_deflection_selects_gamepad"),bUsingGamepadInput);
            StickX(0.f);bUsingGamepadInput=false;SmoothedGamepadMoveInput=FVector::ZeroVector;
        }
        Mode->Referee->Goals=0;ResetPlayer();Mode->ResetBall();Wait=.1f;break;
    case 206:
        {
            // Player camera = Free camera following the player's back. Stage 205 leaves a pad stick value the
            // engine keeps re-sending; release every key and axis first.
            FlushPressedKeys();ChangeScreen(EScreen::Game);ResetPlayer();Mode->ResetBall();Mode->Referee->LastShot=-10.f;
            Mode->Ball->SetWorldLocation(FVector(1500,1000,22),false,nullptr,ETeleportType::TeleportPhysics);
            Saved->CameraMode=1;CameraRig->CameraPivotInitialized=false;Yaw=0;Pitch=-15;
            MoveForward=0;MoveRight=0;SmoothedGamepadMoveInput=FVector::ZeroVector;bUsingGamepadInput=false;
            Avatar->SetActorRotation(FRotator(0,90,0));
            LookX(10);LookY(10);GamepadLookX(1);GamepadLookY(1);
            Check(TEXT("camera_player_ignores_look_input"),Yaw==0.f&&Pitch==-15.f);
            Wait=2.f;break; // a 90 degree swing at the 90 deg/s follow cap, easing in at the end
        }
    case 207:
        {
            UE_LOG(LogTemp,Display,TEXT("PLAYER_CAMERA standing yaw=%f facing=%f"),Yaw,Avatar->GetActorRotation().Yaw);
            Check(TEXT("camera_player_settles_behind_back"),FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw,Avatar->GetActorRotation().Yaw))<3.f);
            Screenshot(TEXT("15_PlayerCamera_Behind"));
            PlayerCameraStartYaw=Yaw;Wait=1.2f;break; // per tick: W
        }
    case 208:
        {
            const float RunYaw=Avatar->GetVelocity().Rotation().Yaw;
            UE_LOG(LogTemp,Display,TEXT("PLAYER_CAMERA forward yaw=%f run_yaw=%f speed=%f"),Yaw,RunYaw,Avatar->GetVelocity().Size2D());
            Check(TEXT("camera_player_forward_runs_straight"),Avatar->GetVelocity().Size2D()>300.f&&FMath::Abs(FMath::FindDeltaAngleDegrees(PlayerCameraStartYaw,RunYaw))<5.f&&FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw,RunYaw))<5.f);
            PlayerCameraStartYaw=Avatar->GetActorRotation().Yaw;PlayerCameraTurnTotal=0.f;Wait=1.2f;break; // per tick: A
        }
    case 209:
        {
            // Holding "left" with the camera on the player's back is a continuous left turn (the camera
            // follows, so left stays 90 degrees off it): the turn accumulates and the camera trails the facing.
            const float Lag=FMath::FindDeltaAngleDegrees(Yaw,Avatar->GetActorRotation().Yaw);
            UE_LOG(LogTemp,Display,TEXT("PLAYER_CAMERA left turned_total=%f camera_lag=%f speed=%f"),PlayerCameraTurnTotal,Lag,Avatar->GetVelocity().Size2D());
            // ...at the camera's capped follow rate: a gentle arc (90 deg/s), never a spin.
            Check(TEXT("camera_player_left_keeps_turning_left"),PlayerCameraTurnTotal<-90.f&&PlayerCameraTurnTotal>-300.f&&Lag<0.f&&Lag>-100.f&&Avatar->GetVelocity().Size2D()>400.f);
            Screenshot(TEXT("16_PlayerCamera_TurnLeft"));
            PlayerCameraStartYaw=Yaw;Wait=1.2f;break; // per tick: S
        }
    case 210:
        {
            const float Turned=FMath::Abs(FMath::FindDeltaAngleDegrees(PlayerCameraStartYaw,Yaw));
            const float RunVsCamera=FMath::FindDeltaAngleDegrees(Yaw,Avatar->GetVelocity().Rotation().Yaw);
            UE_LOG(LogTemp,Display,TEXT("PLAYER_CAMERA back camera_turned=%f run_vs_camera=%f speed=%f"),Turned,RunVsCamera,Avatar->GetVelocity().Size2D());
            // Running back: the camera already swings round while "back" is held, at most 90 deg/s
            // (1.2 s -> 108 degrees, plus one frame of stage timing).
            Check(TEXT("camera_player_turns_while_running_back"),Turned>30.f&&Turned<=120.f&&Avatar->GetVelocity().Size2D()>300.f);
            Forward(0);Right(0);MoveForward=0;MoveRight=0;
            Saved->CameraMode=0;Yaw=0;Pitch=-15;CameraRig->CameraPivotInitialized=false;
            ResetPlayer();Mode->ResetBall();Wait=.1f;break;
        }
    case 211:
    case 212:
        {
            // Creator preview: every clip loops; the goal salto loops back to where the celebration starts.
            const FString Wanted=TestStage_Latest==211?TEXT("Kick_Right"):TEXT("Salto_Shoot");
            if(TestStage_Latest==212)
            {
                const UAnimSequence* Kick=Avatar->Animations.FindRef(TEXT("Kick_Right"));
                UE_LOG(LogTemp,Display,TEXT("PREVIEW_LOOP kick time=%f length=%f loops=%d"),Avatar->AnimationTime,Kick?Kick->GetPlayLength():0.f,Avatar->AnimationLoops);
                Check(TEXT("creator_preview_loops"),Avatar->PreviewAnimation&&Avatar->CurrentAnimation==TEXT("Kick_Right")&&Avatar->AnimationLoops&&Kick&&Avatar->AnimationTime<Kick->GetPlayLength()-.05f);
            }
            ChangeScreen(EScreen::Editor);
            for(int32 Step=0;Step<40&&!(Avatar->PreviewAnimation&&Avatar->CurrentAnimation==Wanted);++Step)CycleAnimationPreview(1);
            const UAnimSequence* Clip=Avatar->Animations.FindRef(Wanted);
            Wait=Clip?Clip->GetPlayLength()*1.3f:.5f;break;
        }
    case 213:
        {
            const UAnimSequence* Salto=Avatar->Animations.FindRef(TEXT("Salto_Shoot"));
            UE_LOG(LogTemp,Display,TEXT("PREVIEW_LOOP salto time=%f start=%f length=%f"),Avatar->AnimationTime,Avatar->AnimationLoopStart,Salto?Salto->GetPlayLength():0.f);
            Check(TEXT("creator_preview_salto_loops_from_celebration_start"),Avatar->CurrentAnimation==TEXT("Salto_Shoot")&&Avatar->AnimationLoops&&Avatar->AnimationLoopStart>.1f&&
                Avatar->AnimationTime>=Avatar->AnimationLoopStart-.001f&&Salto&&Avatar->AnimationTime<Salto->GetPlayLength()-.05f);
            ChangeScreen(EScreen::Game);ResetPlayer();Wait=.1f;break;
        }
    case 214:
        if(FParse::Param(FCommandLine::Get(),TEXT("ThinGeometryOnly")))ChangeScreen(EScreen::Game);
        ResetPlayer();Mode->ResetBall();Wait=.2f;break;
    case 215:case 216:case 217:case 218:
    {
        // Thin goal geometry must stop the hardest shot at any fixed frame rate: at 20 FPS a full-power ball moves
        // ~170 cm per frame, while a post is 30 cm thick and the net 8-10 cm. Each stage judges the previous launch and
        // fires the next one: right post, crossbar, then the rear net from inside the goal.
        AErlingStylizedGoal* Goal=nullptr;
        for(TActorIterator<AErlingStylizedGoal> It(GetWorld());It;++It)if(It->GetActorLocation().X>0.f){Goal=*It;break;}
        if(TestStage_Latest==215||!Goal)Check(TEXT("thin_geometry_goal_found"),Goal!=nullptr);
        if(!Goal){Wait=.1f;break;}
        // The box components share the goal's orientation; their forward axis points from the pitch into the net.
        const FVector Into=Goal->CrossbarCollision->GetForwardVector().GetSafeNormal2D();
        const FVector Post=Goal->RightPostCollision->GetComponentLocation(),Bar=Goal->CrossbarCollision->GetComponentLocation();
        const FVector NetStart=Bar+Into*20.f-FVector(0,0,Bar.Z-Goal->GetActorLocation().Z-100.f);
        // Launch speed is at most 3200 cm/s forward plus up to 1300 cm/s lift (AFootballMode::ShotVelocity), i.e. ~3455 cm/s.
        constexpr float FullPower=3500.f;
        const FVector Ball=Mode->Ball->GetComponentLocation();
        const float BallSpeed2D=Mode->Ball->GetPhysicsLinearVelocity().Size2D();
        const int32 Judged=TestStage_Latest-216;
        // Each launch must play exactly the impact sound of the surface it hit, once.
        static const TCHAR* const ImpactNames[3]={TEXT("post"),TEXT("crossbar"),TEXT("net")};
        static int32 PlayedBefore[3]={};
        if(Judged>=0&&Judged<=2)
        {
            const int32 Played=AudioVideo->PlayCounts.FindRef(ImpactNames[Judged])-PlayedBefore[Judged];
            UE_LOG(LogTemp,Display,TEXT("THIN_GEOMETRY %s sounds=%d"),ImpactNames[Judged],Played);
            Check(*FString::Printf(TEXT("goal_impact_sound_%s_plays_once"),ImpactNames[Judged]),Played==1);
        }
        if(Judged==0||Judged==1)
        {
            const FVector Target=Judged==0?Post:Bar;
            const float Along=FVector::DotProduct(Ball-Target,Into);
            UE_LOG(LogTemp,Display,TEXT("THIN_GEOMETRY %s along=%f speed=%f"),Judged==0?TEXT("post"):TEXT("crossbar"),Along,BallSpeed2D);
            // The ball's centre must still be in front of the 15 cm half-thick frame and near it (not reset or hidden).
            Check(Judged==0?TEXT("thin_geometry_post_stops_full_power_shot"):TEXT("thin_geometry_crossbar_stops_full_power_shot"),Along<-15.f&&Along>-400.f&&Mode->Ball->IsVisible());
        }
        else if(Judged==2)
        {
            const float Along=FVector::DotProduct(Ball-Bar,Into);
            UE_LOG(LogTemp,Display,TEXT("THIN_GEOMETRY net along=%f speed=%f z=%f"),Along,BallSpeed2D,Ball.Z);
            // The rear net is at ~206 cm behind the goal mouth at the launch height; passing it means the ball tunnelled.
            Check(TEXT("thin_geometry_net_holds_full_power_shot"),Along>0.f&&Along<250.f&&BallSpeed2D<100.f&&Mode->Ball->IsVisible());
        }
        const int32 Launch=TestStage_Latest-215;
        if(Launch<=2)
        {
            for(int32 I=0;I<3;++I)PlayedBefore[I]=AudioVideo->PlayCounts.FindRef(ImpactNames[I]);
            Mode->Referee->Scored=Launch==2; // The net shot starts behind the goal line; it must not count as a goal.
            const FVector Start=Launch==0?Post-Into*300.f:Launch==1?Bar-Into*300.f:NetStart;
            Mode->Ball->SetPhysicsLinearVelocity(FVector::ZeroVector);Mode->Ball->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
            Mode->Ball->SetWorldLocation(Start,false,nullptr,ETeleportType::TeleportPhysics);
            Mode->Ball->SetPhysicsLinearVelocity(Into*FullPower);
            Wait=Launch==2?.5f:.3f;break;
        }
        Mode->ResetBall();ResetPlayer();Wait=.1f;break;
    }
    // Face reactions: each stage judges the face asked for by the previous event, then raises the next one.
    // FaceStyles indices: 0 angry, 2 joy, 3 shocked, 4 sleepy, 5 tired.
    case 219:
        if(FParse::Param(FCommandLine::Get(),TEXT("FaceOnly")))ChangeScreen(EScreen::Game);
        ResetPlayer();Mode->ResetBall();
        {
            // A known chosen face (Smile) that differs from every reaction, so each check proves a real change.
            TArray<int32> Kit=Selection;if(Kit.IsValidIndex(1))Kit[1]=0;Avatar->ApplyKit(Kit,Catalog);
        }
        Wait=6.f;break;
    case 220:case 221:case 222:case 223:case 224:case 225:case 226:case 227:case 228:case 229:case 230:case 231:case 232:case 233:case 234:case 235:
    {
        AErlingStylizedGoal* Goal=nullptr;
        for(TActorIterator<AErlingStylizedGoal> It(GetWorld());It;++It)if(It->GetActorLocation().X>0.f){Goal=*It;break;}
        if(!Goal){Check(TEXT("face_goal_found"),false);Wait=.1f;break;}
        const FVector Into=Goal->CrossbarCollision->GetForwardVector().GetSafeNormal2D();
        auto Launch=[Mode](const FVector& From,const FVector& Velocity)
        {
            Mode->Ball->SetPhysicsLinearVelocity(FVector::ZeroVector);Mode->Ball->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
            Mode->Ball->SetWorldLocation(From,false,nullptr,ETeleportType::TeleportPhysics);
            Mode->Ball->SetPhysicsLinearVelocity(Velocity);
        };
        auto Face=[this,&Check](const TCHAR* Name,int32 Expected)
        {
            UE_LOG(LogTemp,Display,TEXT("FACE %s face=%d expected=%d chosen=%d"),Name,Avatar->NextFace,Expected,Avatar->ChosenFace);
            Check(Name,Avatar->NextFace==Expected);
        };
        Wait=.3f;
        switch(TestStage_Latest)
        {
        case 220:
            Face(TEXT("face_default_is_chosen"),Avatar->ChosenFace);
            Launch(Goal->RightPostCollision->GetComponentLocation()-Into*300.f,Into*3500.f);Wait=.35f;break;
        case 221:
            Face(TEXT("face_surprised_after_post"),3);Mode->ResetBall();Wait=3.f;break;
        case 222:
            Face(TEXT("face_returns_after_reaction"),Avatar->ChosenFace);
            Mode->Referee->StartShot(Avatar);Launch(FVector(0,ErlingPitch::TouchlineY+60.f,60.f),FVector::ZeroVector);Wait=.4f;break;
        case 223:
            Face(TEXT("face_angry_after_miss"),0);Mode->ResetBall();Wait=3.f;break;
        case 224:
        {
            const FVector Mouth=FVector(Goal->CrossbarCollision->GetComponentLocation().X,Goal->GetActorLocation().Y,Goal->GetActorLocation().Z+100.f);
            Mode->Referee->StartShot(Avatar);Launch(Mouth-Into*200.f,Into*1500.f);Wait=.6f;break;
        }
        case 225:
            // Standing still past SleepyAfterIdle would correctly put the player to sleep; restart that clock.
            Face(TEXT("face_joy_after_goal"),2);Mode->ResetBall();Avatar->FaceIdleSeconds=0.f;Wait=5.5f;break;
        case 226:
            Face(TEXT("face_returns_after_goal"),Avatar->ChosenFace);Charging=true;ChargeStarted=GetWorld()->GetTimeSeconds();break;
        case 227:
            Face(TEXT("face_focused_while_charging"),0);CancelPendingActions();Avatar->FaceSprintSeconds=5.f;break;
        case 228:
            Face(TEXT("face_tired_after_long_sprint"),5);Avatar->FaceSprintSeconds=0.f;Avatar->FaceIdleSeconds=25.f;Wait=.4f;break;
        case 229:
            Face(TEXT("face_sleepy_when_idle"),4);ChangeScreen(EScreen::Main);Wait=.5f;break;
        case 230:
        case 232:
        {
            // The menu demo judges its own shots: a goal, then a shot over the touchline.
            const bool GoalShot=TestStage_Latest==230;
            if(GoalShot)Face(TEXT("face_cleared_on_entering_menu"),Avatar->ChosenFace);
            Avatar->ClearFaceReactions();Mode->ResetBall();DemoPhase=3;DemoShotAt=GetWorld()->GetTimeSeconds();
            DemoGoalsBefore=Mode->Referee->Goals;Mode->Referee->StartShot(Avatar);
            if(GoalShot)
            {
                const FVector Mouth=FVector(Goal->CrossbarCollision->GetComponentLocation().X,Goal->GetActorLocation().Y,Goal->GetActorLocation().Z+100.f);
                Launch(Mouth-Into*200.f,Into*1500.f);Wait=.6f;
            }
            else{Launch(FVector(0,ErlingPitch::TouchlineY+60.f,60.f),FVector::ZeroVector);Wait=.4f;}
            break;
        }
        case 231:
            Face(TEXT("face_joy_after_menu_goal"),2);Check(TEXT("face_menu_goal_keeps_score"),Mode->Referee->Goals==DemoGoalsBefore);break;
        case 233:
            Face(TEXT("face_angry_after_menu_miss"),0);ChangeScreen(EScreen::Game);break;
        case 234:
            Face(TEXT("face_menu_reaction_not_carried_into_match"),Avatar->ChosenFace);ChangeScreen(EScreen::Editor);Avatar->React(AFootballPlayer::EFaceReaction::Goal,5.f);break;
        default:
            Face(TEXT("face_chosen_in_creator"),Avatar->ChosenFace);ChangeScreen(EScreen::Game);Avatar->ApplyKit(Selection,Catalog);Mode->ResetBall();ResetPlayer();break;
        }
        break;
    }
    default:
        ErlingTestRun::Finish(LatestRun,TEXT("ERLING_LATEST_CHECKS_COMPLETE"),Report,Report.Contains(TEXT(": FAIL")));return;
    }
    TestStage_Latest++;TestAt=Now+Wait;
}
#endif // !UE_BUILD_SHIPPING
