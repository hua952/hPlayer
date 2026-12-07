#include "logicWorker.h"
#include "baseUserLogic.h"
extern "C"
{
    #include "ffplayCom.h"
}


class decoTh;
class decoThUserLogic: public IUserLogicWorker, public baseUserLogic
{
public:
    enum readState
    {
        readState_mainNotInit,
        readState_thisNeetInit,
        readState_waitPlay,
        readState_ok,
        readState_waiteSubExit,
        readState_willExit,
    };
    decoThUserLogic (decoTh& rServer);
	int onLoopBegin() override;
	int onLoopEnd() override;
	int onLoopFrame() override;
    decoTh& getServer(){return m_rdecoTh;}
    logicWorker&  worker() override;

    int initThis();
    readState  state ();
    void  setState(readState  st);
    void       clean();
    /*
    void sendExitNtfToSub();
    void    sendEmptySubtitleqPack();
    void  sendEmptyAudioPack();
    */
    bool  pausedCache ();
    void  setPausedCache (bool v);
    int queue_attachments_req{0};
    AVFormatContext* getIc();
    AVPacket*  attached_pic ();
    void  setAttached_pic (AVPacket* v);
    int  disposition ();
    void  setDisposition (int v);
private:
    int  m_disposition{0};
    AVPacket*  m_attached_pic{nullptr};
    bool  m_pausedCache{false};
    decoTh& m_rdecoTh;
    readState  m_readState {readState_mainNotInit};
    AVFormatContext* m_ic = nullptr;
    // SDL_mutex* m_wait_mutex= nullptr;
    AVPacket* m_pkt = nullptr;
    int        m_ret = 0;
private:
    int  cpp_stream_component_open_base(int stream_index);
};
