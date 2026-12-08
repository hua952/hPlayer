#include "tSingleton.h"
#include "msg.h"
#include "gLog.h"
#include "myAssert.h"
#include <memory>
#include "loopHandleS.h"
#include "logicWorker.h"
#include "videoDecUserLogic.h"

#include "hPlayerWorkerMgr.h"

#include "playerDataRpc.h"

static int sprocInitvideoDecAsk (videoDecUserLogic& rLogic, videoDec& rServer, const initvideoDecAsk& rAsk, initvideoDecRet& rRet)
{
	gInfo("Rec procInitvideoDecAsk");
    int nRet = procPacketFunRetType_del;
    // rLogic.setState(videoDecUserLogic::videoDecLogicState_thisNeetInit);
    auto ret = rLogic.initVideo(rAsk.m_streamIndex, (AVFormatContext*)(rAsk.m_ic));
    if(ret < 0) [[unlikely]]{
        gError("initVideo error ret = "<<ret<<" streamIndex = "<<rAsk.m_streamIndex);
        rRet.m_result = 1;
        nRet = procPacketFunRetType_exitNow;
    } else {
        rRet.m_attached_pic = (uqword)(&rLogic.videoSt()->attached_pic);
        rRet.m_disposition  = rLogic.videoSt()->disposition;
        rRet.m_result = 0;
        rLogic.setState(videoDecUserLogic::videoDecLogicState_waitPlay);
    }
    return nRet;
}
int  videoDec::procInitvideoDecAsk (const initvideoDecAsk& rAsk, initvideoDecRet& rRet)
{
    return sprocInitvideoDecAsk(*(dynamic_cast<videoDecUserLogic*>(getIUserLogicWorker ())), *this,rAsk, rRet);
}
