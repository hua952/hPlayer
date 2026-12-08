#include "tSingleton.h"
#include "msg.h"
#include "gLog.h"
#include "myAssert.h"
#include <memory>
#include "loopHandleS.h"
#include "logicWorker.h"
#include "audioDecUserLogic.h"

#include "hPlayerWorkerMgr.h"

#include "playerDataRpc.h"

static int sprocInitAudioAsk (audioDecUserLogic& rLogic, audioDec& rServer, const initAudioAsk& rAsk,  initAudioRet& rRet)
{
	gInfo("Rec procInitAudioAsk");
    // rLogic.setState(audioDecUserLogic::audioLogicState_thisNeetInit);
    int nRet = procPacketFunRetType_del;
    auto ret = rLogic.initAudio(rAsk.m_streamIndex, (AVFormatContext*)(rAsk.m_ic));
    if(ret < 0) [[unlikely]]{
        gError("initVideo error ret = "<<ret<<" streamIndex = "<<rAsk.m_streamIndex);
        rRet.m_result = 1;
        nRet = procPacketFunRetType_exitNow;
    } else {
        rRet.m_result = 0;
        rRet.m_audioChannels = rLogic.audioTgt().ch_layout.nb_channels;
        rRet.m_audioFreq = rLogic.audioTgt().freq;
        rLogic.setState(audioDecUserLogic::audioLogicState_waitPlay);
    }
    return nRet;
}
int  audioDec::procInitAudioAsk (const initAudioAsk& rAsk,  initAudioRet& rRet)
{
    return sprocInitAudioAsk(*(dynamic_cast<audioDecUserLogic*>(getIUserLogicWorker ())), *this,rAsk, rRet);
}
