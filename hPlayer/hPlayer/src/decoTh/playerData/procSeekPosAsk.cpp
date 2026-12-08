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
#include "globalData.h"
#include "tSingleton.h"

static int sprocSeekPosAsk (decoThUserLogic& rLogic, decoTh& rServer, const seekPosAsk& rAsk , seekPosRet& rRet)
{
	gInfo("Rec procSeekPosAsk");

    VideoState* is = getVideoState();
    auto& rGlobal = tSingleton<globalData>::single();
    auto& rDecoder = rGlobal.vidDec;
    auto& rVidPackQ = rGlobal.vidPackQ;
    auto& rAudDec = rGlobal.m_audDec;
    auto& rPictQ = rGlobal.m_pictQ;
    auto& rSampQ = rGlobal.m_sampQ;
    auto& rSubPackQ = rGlobal.m_subPackQ;
    auto& rAudioPackQ = rGlobal.m_audioPackQ;
    auto& rExtclk = rGlobal.m_extclk;


    int64_t seek_target = rAsk.m_pos;
    int64_t seek_min    = rAsk.m_seekRel  > 0 ? seek_target -  rAsk.m_seekRel + 2: INT64_MIN;
    int64_t seek_max    = rAsk.m_seekRel  < 0 ? seek_target -  rAsk.m_seekRel - 2: INT64_MAX;
    auto ic = rLogic.getIc();
    auto ret = avformat_seek_file(ic, -1, seek_min, seek_target, seek_max, rAsk.m_seekFlags);
    if (ret < 0) {
        av_log(NULL, AV_LOG_ERROR,
                "%s: error while seeking\n", ic->url);
    } else {
        if (rGlobal.audioStream() >= 0) {
            rAudioPackQ.cleanForSeek();
            // packet_queue_flush(&is->audioq);
        }
        if (rGlobal.subtitleStream() >= 0) {
            rSubPackQ.cleanForSeek();
            // packet_queue_flush(&is->subtitleq);
        }
        if (rGlobal.videoStream() >= 0) {
            rVidPackQ.cleanForSeek();
            // packet_queue_flush(&is->videoq);
        }
        if (rAsk.m_seekFlags & AVSEEK_FLAG_BYTE) {
            // set_clock(&is->extclk, NAN, 0);
            rExtclk.setClock(NAN, 0);
        } else {
            // set_clock(&is->extclk, seek_target / (double)AV_TIME_BASE, 0);
            rExtclk.setClock(seek_target / (double)AV_TIME_BASE, 0);
        }
    }
    rLogic.queue_attachments_req = 1;
    // rRet.m_realPos = 
    // is->eof = 0;
    /*
       if (pausedCache())
       step_to_next_frame(is);
       */
    return procPacketFunRetType_del;
}
int  decoTh::procSeekPosAsk (const seekPosAsk& rAsk , seekPosRet& rRet)
{
    return sprocSeekPosAsk(*(dynamic_cast<decoThUserLogic*>(getIUserLogicWorker ())), *this,rAsk, rRet);
}
