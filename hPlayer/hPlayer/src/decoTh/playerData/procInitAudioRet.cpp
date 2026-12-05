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

static int sprocInitAudioRet (decoThUserLogic& rLogic, decoTh& rServer, const initAudioAsk& rAsk, initAudioRet& rRet)
{
	gInfo("Rec procInitAudioRet");
    auto nRet = procPacketFunRetType_del;
    decUpdateToMainAskMsg  upMsg;
    auto upPack = upMsg.pack();
    auto ic = rLogic.getIc();
    if (ic ) {
        upPack->m_max_frame_duration = (ic->iformat->flags & AVFMT_TS_DISCONT) ? 10.0 : 3600.0;
    }
    if (rRet.m_result) {
        nRet = procPacketFunRetType_exitNow;
    } else {
        upPack->m_audioChannels = rRet.m_audioChannels; // rLogic.audioTgt().ch_layout.nb_channels;
        upPack->m_audioFreq = rRet.m_audioFreq;// rLogic.audioTgt().freq;
        rServer.sendMsg(upMsg);
    }
    return nRet;
}
int  decoTh::procInitAudioRet (const initAudioAsk& rAsk, initAudioRet& rRet)
{
    return sprocInitAudioRet(*(dynamic_cast<decoThUserLogic*>(getIUserLogicWorker ())), *this,rAsk, rRet);
}
