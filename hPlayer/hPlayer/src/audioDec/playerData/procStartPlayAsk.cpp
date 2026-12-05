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

static int sprocStartPlayAsk (audioDecUserLogic& rLogic, audioDec& rServer)
{
	gInfo("Rec procStartPlayAsk");
    rLogic.setState(audioDecUserLogic::audioLogicState_ok);
    return procPacketFunRetType_del;
}
int  audioDec::procStartPlayAsk ()
{
    return sprocStartPlayAsk(*(dynamic_cast<audioDecUserLogic*>(getIUserLogicWorker ())), *this);
}
