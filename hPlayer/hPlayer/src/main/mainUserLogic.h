#include "logicWorker.h"
#include "baseUserLogic.h"
#include <limits>
extern "C"
{
    #include "ffplayCom.h"
}
class main;
class cppFrame;
class mainUserLogic: public IUserLogicWorker, public baseUserLogic
{
public:
    enum mainState 
    {
        mainState_noWindow,
        mainState_haveWindow,
        mainState_waitInitUpdate,
        mainState_OK,
        mainState_willExit,
    };
    mainUserLogic (main& rServer);
	int onLoopBegin() override;
	int onLoopEnd() override;
	int onLoopFrame() override;
    main& getServer(){return m_rmain;}
    logicWorker&  worker() override;
    mainState state();
    void  setState(mainState st);
    
    int initThis();
    void       clean();
    bool  forceRefresh ();
    void  setForceRefresh (bool v);
    int  width ();
    void  setWidth (int v);
    int  height ();
    void  setHeight (int v);
    int  xleft ();
    void  setXleft (int v);
    int  ytop ();
    void  setYtop (int v);
    int  xpos ();
    void  setXpos (int v);
    int  step ();
    void  setStep (int v);
    double  max_frame_duration ();
    void  setMax_frame_duration (double v);
    int  audioChannels ();
    void  setAudioChannels (int v);
    int  audioFreq ();
    void  setAudioFreq (int v);
    double  uiPlayPos ();
    void  setUiPlayPos (double v);
    // void subNeetUpdateNum();

    AVFormatContext* getIc();
    void  setIc(AVFormatContext* ic);
private:
    AVFormatContext* m_ic = nullptr;
    double  m_uiPlayPos{0};
    // char m_neetUpdateNum{2};
    int  m_audioFreq{0};
    int  m_audioChannels{0};
    int frame_drops_late{0};
    int last_i_start{0};
    AVTXContext* rdft{nullptr};
    av_tx_fn rdft_fn{nullptr};
    int m_rdft_bits{0};
    float* real_data{nullptr};
    AVComplexFloat* rdft_data{nullptr};
    double frame_timer{0};
    double last_vis_time{0};
    // AVStream* subtitle_st{nullptr};
    SDL_Texture* vis_texture{nullptr};
    SDL_Texture* sub_texture{nullptr};
    SDL_Texture* vid_texture{nullptr};
    struct SwsContext* m_sub_convert_ctx{nullptr};
    double  m_max_frame_duration{std::numeric_limits<double>::quiet_NaN()};
    int  m_step{0};
    int  m_xpos{0};
    int  m_ytop{0};
    int  m_xleft{0};
    int  m_height{0};
    int  m_width{0};
    bool  m_forceRefresh{false};
    main& m_rmain;
    mainState   m_mainState = mainState_noWindow;
private:
    void seek_chapter(VideoState *is, int incr);
    void   stream_seek(VideoState *is, int64_t pos, int64_t rel, int by_bytes);
    void cpp_stream_toggle_pause(VideoState *is);
    double cpp_compute_target_delay(double delay, VideoState *is);
    double vp_duration(VideoState *is, cppFrame *vp, cppFrame *nextvp);
    void toggle_pause(VideoState *is);
    void step_to_next_frame(VideoState *is);
    void cpp_video_image_display(VideoState *is);
    void video_display(VideoState *is);
    int video_open(VideoState *is);
    void video_audio_display(VideoState *s);
    int ffplay_event_loop();
    void toggle_audio_display();
    void refresh_loop_wait_event(VideoState *is, SDL_Event *event);
    void cpp_video_refresh(void *opaque, double *remaining_time);
};
