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

static int sprocStartPlayAsk (videoDecUserLogic& rLogic, videoDec& rServer)
{
	gInfo("Rec procStartPlayAsk");
    rLogic.setState(videoDecUserLogic::videoDecLogicState_ok);
    return procPacketFunRetType_del;
}
int  videoDec::procStartPlayAsk ()
{
    return sprocStartPlayAsk(*(dynamic_cast<videoDecUserLogic*>(getIUserLogicWorker ())), *this);
}
