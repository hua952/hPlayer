#include "tSingleton.h"
#include "msg.h"
#include "gLog.h"
#include "myAssert.h"
#include <memory>
#include "loopHandleS.h"
#include "logicWorker.h"
#include "mainUserLogic.h"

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
    loopHandleType ths [] = {hPlayerServerTmpID_decoTh, hPlayerServerTmpID_videoDec, hPlayerServerTmpID_audioDec };
    rServer.pushMsgToSomeLocalServer(startMsg, ths, sizeof(ths)/sizeof(ths[0]));
    rLogic.setState(mainUserLogic::mainState_OK);
    return procPacketFunRetType_del;
}
int  main::procDecUpdateToMainAsk (const decUpdateToMainAsk& rAsk )
{
    return sprocDecUpdateToMainAsk(*(dynamic_cast<mainUserLogic*>(getIUserLogicWorker ())), *this,rAsk);
}
