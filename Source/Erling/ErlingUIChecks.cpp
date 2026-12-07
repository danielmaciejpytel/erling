#include "ErlingInterface.h"
#include "ErlingCredits.h"

#if !UE_BUILD_SHIPPING
#include "Football.h"
#include "Components/WidgetSwitcher.h"
#include "Components/Slider.h"
#include "Components/ProgressBar.h"
#include "ErlingShot.h"
#include "Components/CanvasPanel.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "UnrealClient.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "InputCoreTypes.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SWindow.h"
#include "Input/HittestGrid.h"
#include "Layout/WidgetPath.h"
#include "ErlingTestExit.h"

// Opt-in end-to-end checks run against ErlingProfile_Test, never the player's save.
void UErlingInterface::RunUIChecks()
{
    if(FParse::Param(FCommandLine::Get(),TEXT("ShotsOnly")))
    {
        auto* C=Controller.Get();
        if(!C||(!C->Charging&&!C->ShotBufferActive))return;
        UpdateValues();
        const float Power=C->GetShotChargePower();
        const auto Evaluation=C->EvaluateShot(Power,C->Charging?C->ShotChargeAimDirection:C->ShotBufferAimDirection);
        auto CheckShotUI=[C](const TCHAR* Name,bool Passed)
        {
            const FString Line=FString::Printf(TEXT("%s: %s\n"),Name,Passed?TEXT("PASS"):TEXT("FAIL"));
            C->Report+=Line;UE_LOG(LogTemp,Display,TEXT("SHOT_CHECK %s"),*Line);
        };
        FString Expected=Evaluation.Kind==EErlingShotKind::Pass?C->Localize(TEXT("PASS"),TEXT("PODANIE")):
            Evaluation.Kind==EErlingShotKind::Power?C->Localize(TEXT("POWER SHOT"),TEXT("MOCNY STRZAŁ")):
            Evaluation.Kind==EErlingShotKind::UnderBar?C->Localize(TEXT("UNDER THE BAR"),TEXT("POD POPRZECZKĘ")):
            C->Localize(TEXT("OVER THE BAR!"),TEXT("ZA WYSOKO!"));
        if(C->ShotBufferActive)Expected+=C->Localize(TEXT(" · QUEUED"),TEXT(" · OCZEKUJE"));
        const auto* Label=Cast<UTextBlock>(GetWidgetFromName(TEXT("ShotValue")));
        const auto* TopBar=Cast<UProgressBar>(GetWidgetFromName(TEXT("ShotFill")));
        const auto* PlayerBar=Cast<UProgressBar>(GetWidgetFromName(TEXT("PlayerShotFill")));
        CheckShotUI(TEXT("shot_ui_label_matches_launch_kind"),Label&&Label->GetText().ToString()==Expected);
        CheckShotUI(TEXT("shot_ui_both_bars_match_frozen_power"),TopBar&&PlayerBar&&
            FMath::IsNearlyEqual(TopBar->GetPercent(),Power/1.5f,.001f)&&FMath::IsNearlyEqual(PlayerBar->GetPercent(),TopBar->GetPercent(),.001f));
        if(TopBar&&PlayerBar)
        {
            const FLinearColor Color=TopBar->GetFillColorAndOpacity();
            CheckShotUI(TEXT("shot_ui_both_bars_match_kind_color"),Color.Equals(PlayerBar->GetFillColorAndOpacity(),.001f)&&
                (Evaluation.Kind!=EErlingShotKind::UnderBar||Color.G>Color.R)&&
                (Evaluation.Kind!=EErlingShotKind::TooHigh||Color.R>Color.G));
        }
        return;
    }
    if(!FParse::Param(FCommandLine::Get(),TEXT("ErlingUITest"))) return;
    FString Directory=FPaths::ProjectSavedDir()/TEXT("UIChecks");
    FParse::Value(FCommandLine::Get(),TEXT("ErlingUIReport="),Directory);
    // Arm the stale-report cleanup and watchdog before any early return of this suite.
    static ErlingTestRun::FState UIRun;
    if(!UIRun.bStarted)IFileManager::Get().MakeDirectory(*Directory,true);
    ErlingTestRun::Begin(UIRun,TEXT("ui"),Directory/TEXT("checks.txt"));
    if(ErlingTestRun::Watchdog(UIRun,TEXT("ERLING_UI_CHECKS_COMPLETE"),CheckReport))return;
    const double Now=FPlatformTime::Seconds();
    if(NextCheck==0) { NextCheck=Now+6;return; }
    if(Now<NextCheck) return;
    auto* C=Controller.Get();
    if(!C || !C->Saved) return;
    IFileManager::Get().MakeDirectory(*Directory,true);
    auto Check=[this](const TCHAR* Name,bool Passed){CheckReport+=FString::Printf(TEXT("%s %s\n"),Passed?TEXT("PASS"):TEXT("FAIL"),Name);CheckFailed|=!Passed;UE_LOG(LogTemp,Display,TEXT("ERLING_UI_CHECK %s %s"),Passed?TEXT("PASS"):TEXT("FAIL"),Name);};
    auto Click=[this,&Check](FName Name){auto* B=Cast<UErlingUIButton>(GetWidgetFromName(Name));Check(*FString::Printf(TEXT("button_%s"),*Name.ToString()),B&&B->OnClicked.IsBound());if(B)B->OnClicked.Broadcast();};
    auto Key=[](FKey K){auto& App=FSlateApplication::Get();App.ProcessKeyDownEvent(FKeyEvent(K,FModifierKeysState(),0,false,0,0));App.ProcessKeyUpEvent(FKeyEvent(K,FModifierKeysState(),0,false,0,0));};
    // Offscreen windows have no visible OS window; route through their real UMG hit grid.
    auto MouseClick=[this,&Check](FName Name)
    {
        auto* B=GetWidgetFromName(Name);if(!B)return;
        auto& App=FSlateApplication::Get();const auto G=B->GetCachedGeometry();
        const FVector2D P=G.LocalToAbsolute(G.GetLocalSize()*.5f);
        auto Window=App.FindWidgetWindow(B->TakeWidget());if(!Window)return;
        auto Hits=Window->GetHittestGrid().GetBubblePath(P,0,false,0);FWidgetPath Path(MakeArrayView(Hits));
        Check(TEXT("mouse_hit_grid_finds_button"),Path.ContainsWidget(B->GetCachedWidget().Get()));
        TSet<FKey> Pressed;const FModifierKeysState Mod;
        App.RoutePointerMoveEvent(Path,FPointerEvent(0,P,P,Pressed,EKeys::Invalid,0,Mod),true);
        Pressed.Add(EKeys::LeftMouseButton);App.RoutePointerDownEvent(Path,FPointerEvent(0,P,P,Pressed,EKeys::LeftMouseButton,0,Mod));
        Pressed.Empty();App.RoutePointerUpEvent(Path,FPointerEvent(0,P,P,Pressed,EKeys::LeftMouseButton,0,Mod));
    };
    auto Shot=[&](const TCHAR* Name){FScreenshotRequest::RequestScreenshot(Directory/(FString(Name)+TEXT(".png")),true,false);};
    auto UppercaseText=[this,&Check]()
    {
        bool bUppercase=true;
        for(const auto& Entry:Texts)
        {
            const FString Value=Entry.Value->GetText().ToString();
            // Epic's legal notice keeps its prescribed case; all game labels remain uppercase.
            if(Entry.Key==FName(TEXT("EpicCredits"))&&Value==ErlingCredits::EpicNotice) continue;
            if(!Value.IsEmpty()&&Value!=Value.ToUpper()){bUppercase=false;break;}
        }
        Check(TEXT("visible_text_uppercase"),bUppercase);
    };
    auto CreditsNotice=[this,&Check]()
    {
        auto* Notice=Cast<UTextBlock>(GetWidgetFromName(TEXT("EpicCredits")));
        auto* Back=GetWidgetFromName(TEXT("CreditsBackButton"));
        Check(TEXT("epic_credits_exact_wording"),Notice&&Notice->GetText().ToString()==ErlingCredits::EpicNotice);
        if(!Notice||!Back) { Check(TEXT("epic_credits_readable_without_overlap"),false);return; }
        const auto G=Notice->GetCachedGeometry();
        const auto BackG=Back->GetCachedGeometry();
        const auto Root=GetCachedGeometry();
        const FVector2D A=Root.AbsoluteToLocal(G.LocalToAbsolute(FVector2D::ZeroVector));
        const FVector2D Z=Root.AbsoluteToLocal(G.LocalToAbsolute(G.GetLocalSize()));
        const FVector2D BackA=Root.AbsoluteToLocal(BackG.LocalToAbsolute(FVector2D::ZeroVector));
        Check(TEXT("epic_credits_readable_without_overlap"),G.GetLocalSize().X>0&&G.GetLocalSize().Y>0&&
            Notice->GetDesiredSize().Y<=G.GetLocalSize().Y+1&&A.X>=0&&A.Y>=0&&
            Z.X<=Root.GetLocalSize().X+1&&Z.Y<=BackA.Y&&Z.Y<=Root.GetLocalSize().Y+1);
    };
    auto Bounds=[this,&Check](const TCHAR* Name){
        const auto Root=GetCachedGeometry();const FVector2D Size=Root.GetLocalSize();int32 Count=0;bool Valid=true;
        for(const auto& B:Buttons){UWidget* W=B;bool Visible=true;while(W){if(W->GetVisibility()==ESlateVisibility::Collapsed||W->GetVisibility()==ESlateVisibility::Hidden){Visible=false;break;}if(W->GetParent()==ScreenSwitcher && ScreenSwitcher->GetActiveWidget()!=W){Visible=false;break;}W=W->GetParent();}if(!Visible)continue;
            const auto G=B->GetCachedGeometry();const FVector2D A=Root.AbsoluteToLocal(G.LocalToAbsolute(FVector2D::ZeroVector));const FVector2D Z=Root.AbsoluteToLocal(G.LocalToAbsolute(G.GetLocalSize()));Valid&=A.X>=-1&&A.Y>=-1&&Z.X<=Size.X+1&&Z.Y<=Size.Y+1&&G.GetLocalSize().X>0&&G.GetLocalSize().Y>0;++Count;}
        Check(Name,Valid&&Count>0);
    };
    using S=AFootballController::EScreen;
    // Reference renders use the disposable test profile and the default kit (the checks above leave it bald).
    if(FParse::Param(FCommandLine::Get(),TEXT("StorybookUIReview"))&&CheckStage>=24&&CheckStage<=27)
    {
        if(CheckStage==24){C->Saved->Language=0;C->bUsingGamepadInput=FParse::Param(FCommandLine::Get(),TEXT("GamepadHintReview"));C->Saved->Appearance=CheckAppearance;C->Selection=CheckAppearance;C->Avatar->ApplyKit(C->Selection,C->Catalog);C->ChangeScreen(S::Game);RefreshScreen();}
        if(CheckStage==25){UppercaseText();Shot(TEXT("12_HUD_EN"));}
        if(CheckStage==26){C->Saved->Appearance=CheckAppearance;C->Selection=CheckAppearance;C->Avatar->ApplyKit(C->Selection,C->Catalog);C->ChangeScreen(S::Main);RefreshScreen();}
        if(CheckStage==27){UppercaseText();Shot(TEXT("13_Main_Reference_EN"));}
        ++CheckStage;NextCheck=Now+1.1;return;
    }
    // Optional fixed-pose visual evidence for both collar sides after clothing edits.
    if(FParse::Param(FCommandLine::Get(),TEXT("CollarReview"))&&CheckStage>=24&&CheckStage<=29)
    {
        if(CheckStage==24){C->ChangeScreen(S::Editor);C->EditorZoom=1;C->Avatar->PreviewAnimation=true;C->Avatar->SetAnimation(TEXT("Idle_WeightShift"));C->Avatar->PlaybackRate=0;C->Avatar->AnimationTime=1.f;}
        if(CheckStage==25)Shot(TEXT("12_Collar_Left"));
        if(CheckStage==26)C->Avatar->AnimationTime=3.f;
        if(CheckStage==27)Shot(TEXT("13_Collar_Right"));
        if(CheckStage==28)C->Avatar->SetActorRotation(FRotator(0,145,0));
        if(CheckStage==29)Shot(TEXT("14_Collar_Back"));
        ++CheckStage;NextCheck=Now+1.1;return;
    }
    switch(CheckStage)
    {
    case 0:{int32 Width=1920,Height=1080;FParse::Value(FCommandLine::Get(),TEXT("ResX="),Width);FParse::Value(FCommandLine::Get(),TEXT("ResY="),Height);C->ConsoleCommand(FString::Printf(TEXT("r.SetRes %dx%dw"),Width,Height));}C->Saved->Language=1;C->Saved->PauseInSettings=false;C->Saved->Appearance={1,0,1,1,1};C->Selection=C->Saved->Appearance;C->Avatar->ApplyKit(C->Selection,C->Catalog);C->ChangeScreen(S::Main);RefreshScreen();Check(TEXT("designer_blueprint"),GetClass()->GetPathName().Contains(TEXT("WBP_ErlingInterface_C")));Check(TEXT("six_pages"),ScreenSwitcher&&ScreenSwitcher->GetNumWidgets()==6);break;
    case 1:
    {
        UppercaseText();Bounds(TEXT("main_bounds"));{UWidget* Play=GetWidgetFromName(TEXT("PlayButton"));Check(TEXT("main_keyboard_focus"),Play&&Play->HasAnyUserFocus());}
        auto* Panel=Cast<UCanvasPanel>(GetWidgetFromName(TEXT("MainPanel")));
        if(!Panel){Check(TEXT("main_buttons_inside_panel"),false);Check(TEXT("main_backplate_matches_panel"),false);Shot(TEXT("01_Main_PL"));break;}
        const auto G=Panel->GetCachedGeometry();bool Inside=true;
        for(UWidget* Child:Panel->GetAllChildren()) if(Cast<UErlingUIButton>(Child))
        {
            const auto ChildG=Child->GetCachedGeometry();
            const auto A=G.AbsoluteToLocal(ChildG.LocalToAbsolute(FVector2D::ZeroVector));
            const auto Z=G.AbsoluteToLocal(ChildG.LocalToAbsolute(ChildG.GetLocalSize()));
            Inside&=A.X>=0&&A.Y>=0&&Z.X<=G.GetLocalSize().X&&Z.Y<=G.GetLocalSize().Y;
        }
        Check(TEXT("main_buttons_inside_panel"),Inside);
        Check(TEXT("main_backplate_matches_panel"),Panel->GetChildAt(0)&&Panel->GetChildAt(0)->GetCachedGeometry().GetLocalSize().Equals(G.GetLocalSize(),1));
        Shot(TEXT("01_Main_PL"));break;
    }
    case 2:MouseClick(TEXT("CharacterButton"));CheckAppearance=C->Selection;break;
    case 3:Check(TEXT("mouse_opens_character_screen"),C->Screen==S::Editor);Bounds(TEXT("character_bounds"));Shot(TEXT("02_Character_PL"));break;
    case 4:for(int32 I=0;I<C->Catalog.Num();++I){const int32 Old=C->Selection[I];Click(*FString::Printf(TEXT("AppearanceNext%d"),I));Check(*FString::Printf(TEXT("category_%d_next"),I),C->Selection[I]==(Old+1)%C->Catalog[I].Options.Num());Click(*FString::Printf(TEXT("AppearancePrevious%d"),I));Check(*FString::Printf(TEXT("category_%d_previous"),I),C->Selection[I]==Old);}Click(TEXT("PreviewNext"));Check(TEXT("preview_animation"),C->PreviewIndex>=0&&C->Avatar->PreviewAnimation);Click(TEXT("AppearanceNext2"));Click(TEXT("CharacterBackButton"));Check(TEXT("cancel_draft"),C->Screen==S::Main&&C->Selection==CheckAppearance);break;
    case 5:if(UWidget* Character=GetWidgetFromName(TEXT("CharacterButton")))Character->SetUserFocus(C);else Check(TEXT("button_CharacterButton"),false);Key(EKeys::Gamepad_FaceButton_Bottom);Check(TEXT("gamepad_opens_character_screen"),C->Screen==S::Editor);Click(TEXT("AppearanceNext0"));Click(TEXT("SaveAppearanceButton"));{auto* Loaded=Cast<UFootballSave>(UGameplayStatics::LoadGameFromSlot(TEXT("ErlingProfile_Test"),0));Check(TEXT("appearance_saved"),Loaded&&Loaded->Appearance==C->Selection);}break;
    case 6:Shot(TEXT("03_Appearance_Saved"));break;
    case 7:Click(TEXT("CharacterBackButton"));Click(TEXT("SettingsButton"));break;
    case 8:{
        UppercaseText();Bounds(TEXT("settings_bounds"));
        const TCHAR* Names[]={TEXT("MusicSlider"),TEXT("EffectsSlider"),TEXT("SensitivitySlider")};const float Values[]={.25f,.55f,.5f};
        for(int32 I=0;I<3;++I){auto* Slider=Cast<USlider>(GetWidgetFromName(Names[I]));if(!Slider){Check(*FString::Printf(TEXT("slider_%s"),Names[I]),false);continue;}Slider->SetValue(Values[I]);Slider->OnValueChanged.Broadcast(Values[I]);}
        Check(TEXT("music_slider"),FMath::IsNearlyEqual(C->Saved->Volume,.25f)&&C->AudioVideo->Music&&FMath::IsNearlyEqual(C->AudioVideo->Music->VolumeMultiplier,.25f));
        Check(TEXT("effects_slider"),FMath::IsNearlyEqual(C->Saved->EffectsVolume,.55f));Check(TEXT("sensitivity_slider"),FMath::IsNearlyEqual(C->Saved->Sensitivity,1.65f,1.e-4f));
        Click(TEXT("LanguageButton"));{auto PlayLabel=Texts.FindRef(TEXT("PlayButtonLabel"));Check(TEXT("english_translation"),C->Saved->Language==0&&PlayLabel&&PlayLabel->GetText().ToString()==TEXT("PLAY"));}Click(TEXT("LanguageButton"));
        const int32 Camera=C->Saved->CameraMode;Click(TEXT("CameraButton"));Check(TEXT("camera_cycle"),C->Saved->CameraMode==(Camera+1)%3);C->Saved->CameraMode=Camera;
        Click(TEXT("PauseSettingButton"));Check(TEXT("pause_setting_on"),C->Saved->PauseInSettings&&C->IsPaused());Click(TEXT("PauseSettingButton"));Check(TEXT("pause_setting_off"),!C->Saved->PauseInSettings&&!C->IsPaused());RefreshScreen();break;}
    case 9:Shot(TEXT("04_Settings_PL"));break;
    case 10:Click(TEXT("SaveSettingsButton"));{auto* Loaded=Cast<UFootballSave>(UGameplayStatics::LoadGameFromSlot(TEXT("ErlingProfile_Test"),0));Check(TEXT("settings_persisted"),Loaded&&FMath::IsNearlyEqual(Loaded->Volume,.25f)&&FMath::IsNearlyEqual(Loaded->EffectsVolume,.55f)&&FMath::IsNearlyEqual(Loaded->Sensitivity,1.65f,1.e-4f));}Click(TEXT("CreditsButton"));break;
    case 11:UppercaseText();Check(TEXT("credits_screen"),C->Screen==S::Credits);Bounds(TEXT("credits_bounds"));CreditsNotice();Shot(TEXT("05_Credits_PL"));break;
    case 12:Click(TEXT("CreditsBackButton"));Click(TEXT("PlayButton"));Check(TEXT("game_input_restored"),C->Screen==S::Game&&!C->IsPaused()&&!C->bShowMouseCursor);GetWorld()->GetAuthGameMode<AFootballMode>()->Referee->Goals=7;break;
    case 13:UppercaseText();{auto GoalsLabel=Texts.FindRef(TEXT("GoalsValue"));Check(TEXT("live_score"),GoalsLabel&&GoalsLabel->GetText().ToString()==TEXT("07"));}
        {
            // The post-goal prompt must name the button of the device the player is using.
            auto Toast=Texts.FindRef(TEXT("ToastValue"));
            const bool WasGamepad=C->bUsingGamepadInput,WasUsed=C->GoalCelebrationUsed;const float WasUntil=C->GoalUntil;
            C->GoalCelebrationUsed=false;C->GoalUntil=GetWorld()->GetTimeSeconds()+5.f;
            C->bUsingGamepadInput=false;UpdateValues();
            Check(TEXT("goal_prompt_names_keyboard_key"),Toast&&Toast->GetText().ToString()==TEXT("SPACJA: CIESZYNKA"));
            C->bUsingGamepadInput=true;UpdateValues();
            Check(TEXT("goal_prompt_names_gamepad_button"),Toast&&Toast->GetText().ToString()==TEXT("A: CIESZYNKA"));
            C->bUsingGamepadInput=WasGamepad;C->GoalCelebrationUsed=WasUsed;C->GoalUntil=WasUntil;UpdateValues();
        }
        Shot(TEXT("06_HUD_PL"));break;
    case 14:C->Charging=true;C->ChargeStarted=GetWorld()->GetTimeSeconds()-ErlingShot::HoldSecondsFromPower(.9f);UpdateValues();Shot(TEXT("07_Shot_PL"));break;
    case 15:C->Charging=false;C->PauseToggle();break;
    case 16:UppercaseText();Check(TEXT("pause_screen"),C->Screen==S::Pause&&C->IsPaused()&&C->bShowMouseCursor);Bounds(TEXT("pause_bounds"));Shot(TEXT("08_Pause_PL"));break;
    case 17:Key(EKeys::Tab);{UWidget* PauseSettings=GetWidgetFromName(TEXT("PauseSettingsButton"));Check(TEXT("keyboard_tab_navigation"),PauseSettings&&PauseSettings->HasAnyUserFocus());}Click(TEXT("PauseSettingsButton"));Check(TEXT("settings_from_pause"),C->Screen==S::Settings&&C->SettingsReturn==S::Pause&&C->IsPaused());Click(TEXT("SaveSettingsButton"));Check(TEXT("return_to_pause"),C->Screen==S::Pause&&C->IsPaused());Click(TEXT("ResumeButton"));Check(TEXT("resume_game"),C->Screen==S::Game&&!C->IsPaused());break;
    case 18:C->ChangeScreen(S::Editor);C->Saved->Language=0;RefreshScreen();break;
    case 19:UppercaseText();Shot(TEXT("09_Character_EN"));break;
    case 20:Key(EKeys::Escape);Check(TEXT("escape_returns_from_character"),C->Screen==S::Main);break;
    case 21:UppercaseText();Shot(TEXT("10_Main_EN"));break;
    case 22:C->ChangeScreen(S::Settings);break;
    case 23:UppercaseText();Shot(TEXT("11_Settings_EN"));break;
    case 24:C->ChangeScreen(S::Credits);break;
    case 25:UppercaseText();Bounds(TEXT("credits_bounds_en"));CreditsNotice();Shot(TEXT("12_Credits_EN"));break;
    default:
        ErlingTestRun::Finish(UIRun,TEXT("ERLING_UI_CHECKS_COMPLETE"),CheckReport,CheckFailed);break;
    }
    ++CheckStage;NextCheck=Now+1.1;
}
#endif
