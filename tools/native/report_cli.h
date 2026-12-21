#pragma once
#include "report_archive.h"
#include "report_samples.h"
#include <shellapi.h>
namespace reports {
int cli(int argc,char **argv){
    int n=0;
    auto args=CommandLineToArgvW(GetCommandLineW(),&n);
    if(!args||argc!=n)return 2;
    vector<Path> params(args,args+n);
    LocalFree(args);
    if(string(argv[1])=="--compare"){
        if(argc!=3)return 2;
        if(compare(params[2],cout))return 0;
        cerr<<"Invalid comparison archive\n";
        return 1;
    }
    const string details=" Prepare BeforeDraw Draw AfterDraw Manager Lists";
    const map<string,string> heads={
        {"","Time Map Game_s Units FPS Frame Sim AI Active Visibility Present ToPresent ToStep PreScene SceneToPresent Thread% Process% GPU3D% Affinity X Y Start Main Layers End"+details},
        {"--views","FirstEnd Map Game_s X Y Windows Affinity FPS Frame Start Main Layers End"+details},
        {"--passes","FirstEnd Map Game_s X Y Affinity Windows Frames FPS BeforeDraw P43840 P48400 P44FC0 Other N43840 N48400 N44FC0"},
        {"--shadows","FirstEnd Map Game_s X Y Affinity Windows Frames Calls FPS Shadow Prepare Draw Finish Input Output"},
        {"--pacing","View Frames FPS Low1% Low0.1% >100ms >200ms Max_ms Matched SlowAvg_ms SlowSim_ms SlowScene_ms"},
        {"--phases",""},
        {"--inverse","View Samples Invalid Calls Hits Hit_pct Mismatch Disabled Replayed Original_ns Cache_ns"},
        {"--walk-groups","View Scope Filter Getter Shape Samples Calls Matched Positive Unstable Mean_ms Matched_ms"},
        {"--walk","View Scope Samples Invalid Walks Lists Spheres Hits Details Missing Tree_ms Lists_ms Detail_ms"},
        {"--bounds","View Samples Invalid Calls Outside Inside Disagree Replayed Original_ns Candidate_ns"},
        {"--segments","View Mode Site Samples Mean_ms Calls Rejected Repeats Changed Overflow"},
        {"--active-samples","View VTable Method Samples Calls Timer_ms Loop_ms Flush_ms"},
        {"--shadow-prep","View Samples Invalid "+prep+" CheckedCorners RepeatedPoints Failed Bypassed ClipBoxes Matched Hit_pct Points Overflow ClipFailed"},
        {"--shadow-stream","View Samples Invalid "+stream+" other_ms CheckedPairs"},
        {"--main-stream","View Samples Invalid "+stream+" other_ms CheckedPairs"},
        {"--shadow-samples","View Samples "+skin+" "+tails}
    };
    Path root=LR"(D:\Games\Warfare)";
    bool views=false,dir=false;
    string mode;
    for(int i=2;i<n;i++){
        string a=argv[i];
        if(a=="--views")views=true;
        else if(a[0]!='-'&&!dir){root=params[i];dir=true;}
        else if(heads.count(a)&&mode.empty())mode=a;
        else return 2;
    }
    if(views&&mode.empty())mode="--views";
    ifstream input(root/"wto_log.txt");
    if(!input){cerr<<"Cannot open wto_log.txt\n";return 2;}
    auto log=parse(input);
    Table rows;
    if(mode=="--phases"||mode=="--pacing"){
        rows=mode=="--phases"?phases(log):pacing(log);
        if(rows.empty()){cerr<<"Incomplete last benchmark\n";return 1;}
    }else if(mode.empty()||mode=="--views"||mode=="--passes"||mode=="--shadows"){
        ifstream hw(root/"wto_hardware.log");
        rows=windows(log,mode.empty()?parse(hw,false,true):Log{},views,mode);
    }else if(mode=="--shadow-prep"||mode=="--shadow-stream"||mode=="--main-stream"||mode=="--shadow-samples")
        rows=shadows(log,mode);
    else rows=active(log,mode);
    if(!heads.at(mode).empty())cout<<heads.at(mode)<<"\n";
    for(auto &row:rows)cout<<join(row)<<"\n";
    return 0;
}
}
