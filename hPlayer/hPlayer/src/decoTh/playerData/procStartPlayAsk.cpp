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

static int sprocStartPlayAsk (decoThUserLogic& rLogic, decoTh& rServer)
{
	gInfo("Rec procStartPlayAsk");
    rLogic.setState(decoThUserLogic::readState_ok);
    return procPacketFunRetType_del;
}
int  decoTh::procStartPlayAsk ()
{
    return sprocStartPlayAsk(*(dynamic_cast<decoThUserLogic*>(getIUserLogicWorker ())), *this);
}
