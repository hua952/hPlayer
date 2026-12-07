#include "tSingleton.h"
#include "msg.h"
#include "gLog.h"
#include "myAssert.h"
#include <memory>
#include "loopHandleS.h"
#include "logicWorker.h"
#include "decoThUserLogic.h"

#include "hPlayerWorkerMgr.h"

#include "playerDataRpc.h"

static int sprocInitvideoDecRet (decoThUserLogic& rLogic, decoTh& rServer, const initvideoDecAsk& rAsk, initvideoDecRet& rRet)
{
    gInfo("Rec procInitvideoDecRet");
    auto nRet = procPacketFunRetType_del;
    if (rRet.m_result) {
        nRet = procPacketFunRetType_exitNow;
    } else {
        rLogic.setDisposition (rRet.m_disposition);
        rLogic.setAttached_pic ((AVPacket*)(rRet.m_attached_pic));
        if (rAsk.m_audioStreamIndex >= 0) {
            initAudioAskMsg  msg;
            auto p = msg.pack();
            p->m_streamIndex = rAsk.m_audioStreamIndex;
            rServer.sendMsg(msg);
        } else {
            decUpdateToMainAskMsg  upMsg;
            auto upPack = upMsg.pack();
            auto ic = rLogic.getIc();
            if (ic ) {
                upPack->m_max_frame_duration = (ic->iformat->flags & AVFMT_TS_DISCONT) ? 10.0 : 3600.0;
            }
            upPack->m_audioChannels = 0;
            upPack->m_audioFreq = 0;
            rServer.sendMsg(upMsg);
        }
    }
    return nRet;
}
int  decoTh::procInitvideoDecRet (const initvideoDecAsk& rAsk, initvideoDecRet& rRet)
{
    return sprocInitvideoDecRet(*(dynamic_cast<decoThUserLogic*>(getIUserLogicWorker ())), *this,rAsk, rRet);
}
