#include "tSingleton.h"
#include "cppCom.h"
#include "msg.h"
#include "gLog.h"
#include "myAssert.h"
#include <memory>
#include "loopHandleS.h"
#include "logicWorker.h"
#include "mainUserLogic.h"
#include "tSingleton.h"
#include "hPlayerWorkerMgr.h"
#include "playerDataRpc.h"

static int sprocDecUpdateToMainAsk (mainUserLogic& rLogic, main& rServer, const decUpdateToMainAsk& rAsk )
{
	gInfo("Rec procDecUpdateToMainAsk");
    rLogic.setMax_frame_duration (rAsk.m_max_frame_duration);
    rLogic.setAudioChannels (rAsk.m_audioChannels);
    rLogic.setAudioFreq(rAsk.m_audioFreq);
    rLogic.setIc((AVFormatContext*)(rAsk.m_ic));
    startPlayAskMsg  msg;
    // rLogic.subNeetUpdateNum();
    startPlayAskMsg  startMsg;
    // loopHandleType ths [] = {hPlayerServerTmpID_decoTh, hPlayerServerTmpID_videoDec, hPlayerServerTmpID_audioDec };
    auto thId = hPlayerServerTmpID_decoTh;
    rServer.pushMsgToSomeLocalServer(startMsg, (loopHandleType*)(&thId), 1);
    auto& rGlobal = tSingleton<globalData>::single();
    // rServer.pushMsgToSomeLocalServer(startMsg, ths, sizeof(ths)/sizeof(ths[0]));
    if(rGlobal.haveVideoStream ()) {
        startPlayAskMsg  startMsg;
        thId = hPlayerServerTmpID_videoDec;
        rServer.pushMsgToSomeLocalServer(startMsg, (loopHandleType*)(&thId), 1);
    }

    if(rGlobal.haveAudioStream ()) {
        startPlayAskMsg  startMsg;
        thId = hPlayerServerTmpID_audioDec;
        rServer.pushMsgToSomeLocalServer(startMsg, (loopHandleType*)(&thId), 1);
    }
    if (rGlobal.showMode() ==  SHOW_MODE_NONE) {
        if(rGlobal.haveVideoStream()) {
            rGlobal.setShowMode(SHOW_MODE_VIDEO);
        } else {
            if(rGlobal.haveAudioStream()) {
                rGlobal.setShowMode(SHOW_MODE_WAVES);
            } else {
	            gError("have no video have no audio");
            }
        }
    }
    rLogic.setState(mainUserLogic::mainState_OK);
    return procPacketFunRetType_del;
}
int  main::procDecUpdateToMainAsk (const decUpdateToMainAsk& rAsk )
{
    return sprocDecUpdateToMainAsk(*(dynamic_cast<mainUserLogic*>(getIUserLogicWorker ())), *this,rAsk);
}
