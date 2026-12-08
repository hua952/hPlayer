#include "main.h"
#include "mainUserLogic.h"
#include "playerDataRpc.h"


#include "cppCom.h"
#include "cppClock.h"

#include "tSingleton.h"

double mainUserLogic::vp_duration(VideoState *is, cppFrame *vp, cppFrame *nextvp) {
    if (vp->serial == nextvp->serial) {
        double duration = nextvp->pts - vp->pts;
        if (isnan(duration) || duration <= 0 || duration > max_frame_duration ())
            return vp->duration;
        else
            return duration;
    } else {
        return 0.0;
    }
}


int64_t cpp_video_frame_queue_last_pos()
{
    auto& rGlobal = tSingleton<globalData>::single();
    auto& rVidClk = rGlobal.vidClk;
    auto& rPictQ = rGlobal.m_pictQ;
    auto nRet = -1;
    do {
        if (!rPictQ.haveLastFrame()) {
            break;
        }
        auto fp = rPictQ.lastFrame();
        if (fp->serial != rVidClk.serial()) {
            break;
        }
        nRet = fp->pos;
    } while (0);
    return nRet;
}

int64_t cpp_audio_frame_queue_last_pos()
{
    auto& rGlobal = tSingleton<globalData>::single();
    auto& rAudClk = rGlobal.m_audclk;
    auto& rSampQ = rGlobal.m_sampQ;
    auto nRet = -1;
    do {
        if (!rSampQ.haveLastFrame()) {
            break;
        }
        auto fp = rSampQ.lastFrame();
        if (fp->serial != rAudClk.serial()) {
            break;
        }
        nRet = fp->pos;
    } while (0);
    return nRet;
}
void mainUserLogic::toggle_pause(VideoState *is)
{
    cpp_stream_toggle_pause(is);
    setStep(0);
}

static void toggle_mute(VideoState *is)
{

    auto& rGlobal = tSingleton<globalData>::single();
    rGlobal.setMuted(!rGlobal.muted());
    // is->muted = !is->muted;
}

static void update_volume(VideoState *is, int sign, double step)
{
    auto& rGlobal = tSingleton<globalData>::single();
    auto curV = rGlobal.audioVolume();
    double volume_level = curV ? (20 * log(curV / (double)SDL_MIX_MAXVOLUME) / log(10)) : -1000.0;
    int new_volume = lrint(SDL_MIX_MAXVOLUME * pow(10.0, (volume_level + sign * step) / 20.0));
    auto setV = av_clip(curV == new_volume ? (curV + sign) : new_volume, 0, SDL_MIX_MAXVOLUME);
    rGlobal.setAudioVolume(setV);
}


static inline void fill_rectangle(int x, int y, int w, int h)
{
    SDL_Rect rect;
    rect.x = x;
    rect.y = y;
    rect.w = w;
    rect.h = h;
    if (w && h)
        SDL_RenderFillRect(renderer, &rect);
}
static inline int compute_mod(int a, int b)
{
    return a < 0 ? a%b + b : a%b;
}

void mainUserLogic::video_audio_display(VideoState *s)
{
    int i, i_start, x, y1, y, ys, delay, n, nb_display_channels;
    int ch, channels, h, h2;
    int64_t time_diff;
    int rdft_bits, nb_freq;
    auto& rGlobal = tSingleton<globalData>::single();

    for (rdft_bits = 1; (1 << rdft_bits) < 2 * height(); rdft_bits++)
        ;
    nb_freq = 1 << (rdft_bits - 1);

    /* compute display index : center on currently output samples */
    channels = audioChannels(); //s->audio_tgt.ch_layout.nb_channels;
    nb_display_channels = channels;
    if (!rGlobal.paused()) {
        int data_used= rGlobal.showMode() == VideoState::SHOW_MODE_WAVES ? width() : (2*nb_freq);
        n = 2 * channels;
        delay = rGlobal.audio_write_buf_size();
        delay /= n;

        /* to be more precise, we take into account the time spent since
           the last buffer computation */
        if (audio_callback_time) {
            time_diff = av_gettime_relative() - audio_callback_time;
            delay -= (time_diff * audioFreq()) / 1000000;
        }

        delay += 2 * data_used;
        if (delay < data_used)
            delay = data_used;

        i_start= x = compute_mod(rGlobal.sample_array_index() - delay * channels, SAMPLE_ARRAY_SIZE);
        if (rGlobal.showMode() == VideoState::SHOW_MODE_WAVES) {
            h = INT_MIN;
            for (i = 0; i < 1000; i += channels) {
                int idx = (SAMPLE_ARRAY_SIZE + x - i) % SAMPLE_ARRAY_SIZE;
                int a = rGlobal.sample_array()[idx];
                int b = rGlobal.sample_array()[(idx + 4 * channels) % SAMPLE_ARRAY_SIZE];
                int c = rGlobal.sample_array()[(idx + 5 * channels) % SAMPLE_ARRAY_SIZE];
                int d = rGlobal.sample_array()[(idx + 9 * channels) % SAMPLE_ARRAY_SIZE];
                int score = a - d;
                if (h < score && (b ^ c) < 0) {
                    h = score;
                    i_start = idx;
                }
            }
        }

        last_i_start = i_start;
    } else {
        i_start = last_i_start;
    }

    if (rGlobal.showMode() == VideoState::SHOW_MODE_WAVES) {
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);

        /* total height for one channel */
        h = height() / nb_display_channels;
        /* graph height / 2 */
        h2 = (h * 9) / 20;
        for (ch = 0; ch < nb_display_channels; ch++) {
            i = i_start + ch;
            y1 = ytop() + ch * h + (h / 2); /* position of center line */
            for (x = 0; x < width(); x++) {
                y = (rGlobal.sample_array()[i] * h2) >> 15;
                if (y < 0) {
                    y = -y;
                    ys = y1 - y;
                } else {
                    ys = y1;
                }
                fill_rectangle(xleft() + x, ys, 1, y);
                i += channels;
                if (i >= SAMPLE_ARRAY_SIZE)
                    i -= SAMPLE_ARRAY_SIZE;
            }
        }

        SDL_SetRenderDrawColor(renderer, 0, 0, 255, 255);

        for (ch = 1; ch < nb_display_channels; ch++) {
            y = ytop() + ch * h;
            fill_rectangle(xleft(), y, width(), 1);
        }
    } else {
        int err = 0;
        if (realloc_texture(&vis_texture, SDL_PIXELFORMAT_ARGB8888, width(), height(), SDL_BLENDMODE_NONE, 1) < 0)
            return;

        if (xpos() >= width())
            setXpos (0);
        nb_display_channels= FFMIN(nb_display_channels, 2);
        if (rdft_bits != m_rdft_bits) {
            const float rdft_scale = 1.0;
            av_tx_uninit(&rdft);
            av_freep(&real_data);
            av_freep(&rdft_data);
            m_rdft_bits = rdft_bits;
            real_data = (float*)av_malloc_array(nb_freq, 4 *sizeof(*real_data));
            rdft_data = (AVComplexFloat*)av_malloc_array(nb_freq + 1, 2 *sizeof(*rdft_data));
            err = av_tx_init(&rdft, &rdft_fn, AV_TX_FLOAT_RDFT,
                             0, 1 << rdft_bits, &rdft_scale, 0);
        }
        if (err < 0 || !rdft_data) {
            av_log(NULL, AV_LOG_ERROR, "Failed to allocate buffers for RDFT, switching to waves display\n");
            rGlobal.setShowMode(VideoState::SHOW_MODE_WAVES);
        } else {
            float *data_in[2];
            AVComplexFloat *data[2];
            SDL_Rect rect = {.x = xpos(), .y = 0, .w = 1, .h = height()};
            uint32_t *pixels;
            int pitch;
            for (ch = 0; ch < nb_display_channels; ch++) {
                data_in[ch] = real_data + 2 * nb_freq * ch;
                data[ch] = rdft_data + nb_freq * ch;
                i = i_start + ch;
                for (x = 0; x < 2 * nb_freq; x++) {
                    double w = (x-nb_freq) * (1.0 / nb_freq);
                    data_in[ch][x] = rGlobal.sample_array()[i] * (1.0 - w * w);
                    i += channels;
                    if (i >= SAMPLE_ARRAY_SIZE)
                        i -= SAMPLE_ARRAY_SIZE;
                }
                rdft_fn(rdft, data[ch], data_in[ch], sizeof(float));
                data[ch][0].im = data[ch][nb_freq].re;
                data[ch][nb_freq].re = 0;
            }
            /* Least efficient way to do this, we should of course
             * directly access it but it is more than fast enough. */
            if (!SDL_LockTexture(vis_texture, &rect, (void **)&pixels, &pitch)) {
                pitch >>= 2;
                pixels += pitch * height();
                for (y = 0; y < height(); y++) {
                    double w = 1 / sqrt(nb_freq);
                    int a = sqrt(w * sqrt(data[0][y].re * data[0][y].re + data[0][y].im * data[0][y].im));
                    int b = (nb_display_channels == 2 ) ? sqrt(w * hypot(data[1][y].re, data[1][y].im))
                                                        : a;
                    a = FFMIN(a, 255);
                    b = FFMIN(b, 255);
                    pixels -= pitch;
                    *pixels = (a << 16) + (b << 8) + ((a+b) >> 1);
                }
                SDL_UnlockTexture(vis_texture);
            }
            SDL_RenderCopy(renderer, vis_texture, NULL, NULL);
        }
        if (!rGlobal.paused()) {
            setXpos(xpos() + 1);
            // s->xpos++;
        }
    }
}
static void cleanVideoDec()
{
    auto& rGlobal = tSingleton<globalData>::single();
    auto& rDecoder = rGlobal.vidDec;
    av_packet_free(&rDecoder.pkt);
    avcodec_free_context(&rDecoder.avctx);
}
static void stream_component_close(VideoState *is, int stream_index)
{
    auto& rGlobal = tSingleton<globalData>::single();
    AVFormatContext *ic = rGlobal.getIc(); // is->pic;
    AVCodecParameters *codecpar;

    if (stream_index < 0 || stream_index >= ic->nb_streams)
        return;
    codecpar = ic->streams[stream_index]->codecpar;

    switch (codecpar->codec_type) {
    case AVMEDIA_TYPE_AUDIO:
        SDL_CloseAudioDevice(audio_dev);
        // swr_free(&is->swr_ctx);
        /*
        av_freep(&is->audio_buf1);
        is->audio_buf1_size = 0;
        is->audio_buf = NULL;
        if (is->rdft) {
            av_tx_uninit(&is->rdft);
            av_freep(&is->real_data);
            av_freep(&is->rdft_data);
            is->rdft = NULL;
            m_rdft_bits = 0;
        }
        */
        break;
    case AVMEDIA_TYPE_VIDEO:
        {
            cleanVideoDec ();
                    }
        break;
    case AVMEDIA_TYPE_SUBTITLE:
                break;
    default:
        break;
    }

    ic->streams[stream_index]->discard = AVDISCARD_ALL;
    switch (codecpar->codec_type) {
    case AVMEDIA_TYPE_AUDIO:
        //is->audio_st = NULL;
        // rGlobal.setAudioSt(NULL);
        //is->audio_stream = -1;
        rGlobal.setAudioStream(-1);
        break;
    case AVMEDIA_TYPE_VIDEO:
        //is->video_st = NULL;
        // is->video_stream = -1;
        // rGlobal.setVideoSt(nullptr);
        rGlobal.setVideoStream(-1);
        break;
    case AVMEDIA_TYPE_SUBTITLE:
        // is->subtitle_st = NULL;
        //is->subtitle_stream = -1;
        rGlobal.setSubtitleStream (-1);
        break;
    default:
        break;
    }
}
extern "C"
{
void stream_close(VideoState *is)
{
    
    auto& rGlobal = tSingleton<globalData>::single();
    if (rGlobal.audioStream() >= 0)
        stream_component_close(is, rGlobal.audioStream());
    if (rGlobal.videoStream() >= 0)
        stream_component_close(is, rGlobal.videoStream());
    if (rGlobal.subtitleStream() >= 0)
        stream_component_close(is, rGlobal.subtitleStream());

    auto ic = rGlobal.getIc();
    avformat_close_input(&ic);
    rGlobal.setIc(nullptr);

    // sws_freeContext(is->sub_convert_ctx);
/*    
    av_free(is->filename);
    if (is->vis_texture)
        SDL_DestroyTexture(is->vis_texture);
    if (is->vid_texture)
        SDL_DestroyTexture(is->vid_texture);
    if (is->sub_texture)
        SDL_DestroyTexture(is->sub_texture);
        */
    av_free(is);
}
} //extern "C"

void do_exit(VideoState *is)
{
    if (is) {
        stream_close(is);
    }
    if (renderer)
        SDL_DestroyRenderer(renderer);
    if (vk_renderer)
        vk_renderer_destroy(vk_renderer);
    if (window)
        SDL_DestroyWindow(window);
    uninit_opts();
    for (int i = 0; i < nb_vfilters; i++)
        av_freep(&vfilters_list[i]);
    av_freep(&vfilters_list);
    av_freep(&video_codec_name);
    av_freep(&audio_codec_name);
    av_freep(&subtitle_codec_name);
    av_freep(&input_filename);
    avformat_network_deinit();
    if (show_status)
        printf("\n");
    SDL_Quit();
    av_log(NULL, AV_LOG_QUIET, "%s", "");
    exit(0);
}

/*
static void stream_cycle_channel(VideoState *is, int codec_type)
{
    AVFormatContext *ic = is->ic;
    int start_index, stream_index;
    int old_index;
    AVStream *st;
    AVProgram *p = NULL;
    int nb_streams = is->ic->nb_streams;

    if (codec_type == AVMEDIA_TYPE_VIDEO) {
        start_index = is->last_video_stream;
        old_index = is->video_stream;
    } else if (codec_type == AVMEDIA_TYPE_AUDIO) {
        start_index = is->last_audio_stream;
        old_index = is->audio_stream;
    } else {
        start_index = is->last_subtitle_stream;
        old_index = is->subtitle_stream;
    }
    stream_index = start_index;

    if (codec_type != AVMEDIA_TYPE_VIDEO && is->video_stream != -1) {
        p = av_find_program_from_stream(ic, NULL, is->video_stream);
        if (p) {
            nb_streams = p->nb_stream_indexes;
            for (start_index = 0; start_index < nb_streams; start_index++)
                if (p->stream_index[start_index] == stream_index)
                    break;
            if (start_index == nb_streams)
                start_index = -1;
            stream_index = start_index;
        }
    }

    for (;;) {
        if (++stream_index >= nb_streams)
        {
            if (codec_type == AVMEDIA_TYPE_SUBTITLE)
            {
                stream_index = -1;
                is->last_subtitle_stream = -1;
                goto the_end;
            }
            if (start_index == -1)
                return;
            stream_index = 0;
        }
        if (stream_index == start_index)
            return;
        st = is->ic->streams[p ? p->stream_index[stream_index] : stream_index];
        if (st->codecpar->codec_type == codec_type) {
            switch (codec_type) {
            case AVMEDIA_TYPE_AUDIO:
                if (st->codecpar->sample_rate != 0 &&
                    st->codecpar->ch_layout.nb_channels != 0)
                    goto the_end;
                break;
            case AVMEDIA_TYPE_VIDEO:
            case AVMEDIA_TYPE_SUBTITLE:
                goto the_end;
            default:
                break;
            }
        }
    }
 the_end:
    if (p && stream_index != -1)
        stream_index = p->stream_index[stream_index];
    av_log(NULL, AV_LOG_INFO, "Switch %s stream from #%d to #%d\n",
           av_get_media_type_string((AVMediaType)codec_type),
           old_index,
           stream_index);

    stream_component_close(is, old_index);
    stream_component_open(is, stream_index);
}
*/

static void toggle_full_screen(VideoState *is)
{
    is_full_screen = !is_full_screen;
    SDL_SetWindowFullscreen(window, is_full_screen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}

void mainUserLogic::toggle_audio_display()
{
    auto& rGlobal = tSingleton<globalData>::single();
    auto is = getVideoState();
    int next = rGlobal.showMode();
    do {
        next = (next + 1) % VideoState::SHOW_MODE_NB;
    } while (next != rGlobal.showMode() && (next == VideoState::SHOW_MODE_VIDEO && !rGlobal.haveVideoStream() || next != VideoState::SHOW_MODE_VIDEO && !rGlobal.haveAudioStream()));
    if (rGlobal.showMode() != next) {
        setForceRefresh(true);
        // is->force_refresh = 1;
        rGlobal.setShowMode(next);
    }
}

void mainUserLogic::seek_chapter(VideoState *is, int incr)
{
    int64_t pos = cpp_get_master_clock(is) * AV_TIME_BASE;
    int i;
    auto ic = getIc();
    if (!ic->nb_chapters)
        return;

    /* find the current chapter */
    for (i = 0; i < ic->nb_chapters; i++) {
        AVChapter *ch = ic->chapters[i];
        if (av_compare_ts(pos, AV_TIME_BASE_Q, ch->start, ch->time_base) < 0) {
            i--;
            break;
        }
    }

    i += incr;
    i = FFMAX(i, 0);
    if (i >= ic->nb_chapters)
        return;

    av_log(NULL, AV_LOG_VERBOSE, "Seeking to chapter %d.\n", i);
    stream_seek(is, av_rescale_q(ic->chapters[i]->start, ic->chapters[i]->time_base,
                                 AV_TIME_BASE_Q), 0, 0);
}

double mainUserLogic::cpp_compute_target_delay(double delay, VideoState *is)
{
    double sync_threshold, diff = 0;
    auto& rGlobal = tSingleton<globalData>::single();
    auto& rVidClk = rGlobal.vidClk;

    /* update delay to follow master synchronisation source */
    if (cpp_get_master_sync_type(is) != AV_SYNC_VIDEO_MASTER) {
        /* if video is slave, we try to correct big delays by
           duplicating or deleting a frame */
        // diff = get_clock(&is->vidclk) - cpp_get_master_clock(is);
        diff = rVidClk.getClock() - cpp_get_master_clock(is);

        /* skip or repeat frame. We take into account the
           delay to compute the threshold. I still don't know
           if it is the best guess */
        sync_threshold = FFMAX(AV_SYNC_THRESHOLD_MIN, FFMIN(AV_SYNC_THRESHOLD_MAX, delay));
        if (!isnan(diff) && fabs(diff) < max_frame_duration ()) {
            if (diff <= -sync_threshold)
                delay = FFMAX(0, delay + diff);
            else if (diff >= sync_threshold && delay > AV_SYNC_FRAMEDUP_THRESHOLD)
                delay = delay + diff;
            else if (diff >= sync_threshold)
                delay = 2 * delay;
        }
    }

    av_log(NULL, AV_LOG_TRACE, "video: delay=%0.3f A-V=%f\n",
            delay, -diff);

    return delay;
}

void mainUserLogic::cpp_stream_toggle_pause(VideoState *is)
{

    auto& rGlobal = tSingleton<globalData>::single();
    // auto& rVidPackQ = rGlobal.vidPackQ;
    auto& rVidClk = rGlobal.vidClk;
    auto& rAudClk = rGlobal.m_audclk;
    auto& rExtclk = rGlobal.m_extclk;
    auto bP = rGlobal.paused();
    if (rGlobal.paused()) {
        // is->frame_timer += av_gettime_relative() / 1000000.0 - is->vidclk.last_updated;
        frame_timer += av_gettime_relative() / 1000000.0 - rVidClk.lastUpdated();
        // if (is->read_pause_return != AVERROR(ENOSYS)) {
            // is->vidclk.paused = 0;
            //rVidClk.setPaused(0);
        //}
        // set_clock(&is->vidclk, get_clock(&is->vidclk), is->vidclk.serial);
        rVidClk.setClock(rVidClk.getClock(), rVidClk.serial());
    }
    //set_clock(&is->extclk, get_clock(&is->extclk), is->extclk.serial);
    rExtclk.setClock(rExtclk.getClock(), rExtclk.serial());
    bP = !bP;
    rGlobal.setPaused (bP);
    //is->paused =  !is->paused;
    rVidClk.setPaused(bP);
    rAudClk.setPaused(bP);
    rExtclk.setPaused(bP);
}


void mainUserLogic::step_to_next_frame(VideoState *is)
{
    /* if the stream is paused unpause it, then step */
    auto& rGlobal = tSingleton<globalData>::single();
    if (rGlobal.paused())
        cpp_stream_toggle_pause(is);
    setStep(1);
}


mainUserLogic::mainUserLogic (main& rServer):m_rmain(rServer)
{

}

int mainUserLogic::onLoopBegin()
{
    int nRet = 0;
    do {
        auto is = getVideoState();
        if (!is) [[unlikely]]{
            nRet = procPacketFunRetType_exitAfterLoop;
            break;
        }
        mainInitOKAskMsg msg;
        getServer().sendMsg(msg);
        setState(mainState_waitInitUpdate);
    } while (0);
    return nRet;
}

int mainUserLogic::onLoopFrame()
{
    int nRet = 0;
    auto& rGlobal = tSingleton<globalData>::single();
    do {
        if (rGlobal.abort())  [[unlikely]]{
            nRet = procPacketFunRetType_exitNow;
            break;
        }
        if (mainState_willExit== m_mainState) [[unlikely]]{
            nRet = procPacketFunRetType_exitAfterLoop;
            break;
        }
        auto nR = ffplay_event_loop ();
        if (nR) {
            rGlobal.setAbort(true);
            // readPackExitNtfAskMsg msg;
            // getServer().sendMsg(msg);

            // setState(mainUserLogic::mainState_willExit);
            // getServer().ntfOtherLocalServerExit();
        }
    } while (0);
    return nRet;
}

int mainUserLogic::onLoopEnd()
{
    int nRet = 0;
    do {
        if(m_sub_convert_ctx) {
            sws_freeContext(m_sub_convert_ctx);
        }
    if (vis_texture)
        SDL_DestroyTexture(vis_texture);
    if (vid_texture)
        SDL_DestroyTexture(vid_texture);
    if (sub_texture){
        SDL_DestroyTexture(sub_texture);
    }
        // subtitle_st = nullptr;
    if (rdft) {
            av_tx_uninit(&rdft);
            av_freep(&real_data);
             av_freep(&rdft_data);
            rdft = NULL;
            m_rdft_bits = 0;
        }
    } while (0);
    return nRet;
}
/* handle an event sent by the GUI */
/*static void event_loop(VideoState *cur_stream)*/



mainUserLogic::mainState  mainUserLogic:: state()
{
    return m_mainState;
}

void   mainUserLogic:: setState(mainState st)
{
    m_mainState = st;
}

int  mainUserLogic:: initThis()
{
    int  nRet = 0;
    do {
    } while (0);
    return nRet;
}

void        mainUserLogic:: clean()
{
    do {
    } while (0);
}
/*
static double compute_target_delay(double delay, VideoState *is)
{
    double sync_threshold, diff = 0;

    auto& rGlobal = tSingleton<globalData>::single();
    auto& rVidClk = rGlobal.vidClk;
    if (cpp_get_master_sync_type(is) != AV_SYNC_VIDEO_MASTER) {
        diff = rVidClk.getClock() - cpp_get_master_clock(is);
        sync_threshold = FFMAX(AV_SYNC_THRESHOLD_MIN, FFMIN(AV_SYNC_THRESHOLD_MAX, delay));
        if (!isnan(diff) && fabs(diff) < max_frame_duration ()) {
            if (diff <= -sync_threshold)
                delay = FFMAX(0, delay + diff);
            else if (diff >= sync_threshold && delay > AV_SYNC_FRAMEDUP_THRESHOLD)
                delay = delay + diff;
            else if (diff >= sync_threshold)
                delay = 2 * delay;
        }
    }
    av_log(NULL, AV_LOG_TRACE, "video: delay=%0.3f A-V=%f\n",
            delay, -diff);
    return delay;
}
*/

static void update_video_pts(VideoState *is, double pts, int serial)
{
    /* update current video pts */
    auto& rGlobal = tSingleton<globalData>::single();
    auto& rVidClk = rGlobal.vidClk;
    auto& rExtclk = rGlobal.m_extclk;

    rVidClk.setClock(pts, serial);
    cpp_sync_clock_to_slave(rExtclk, rVidClk);
}

void mainUserLogic::cpp_video_image_display(VideoState *is)
{
    // Frame *vp;
    // Frame *sp = NULL;
    cppFrame *vp;
    cppFrame *sp = NULL;

    SDL_Rect rect;

    auto& rGlobal = tSingleton<globalData>::single();
    // auto& rDecoder = rGlobal.vidDec;
    // auto& rVidPackQ = rGlobal.vidPackQ;
    // auto& rVidClk = rGlobal.vidClk;
    auto& rPictQ  = rGlobal.m_pictQ;
    auto& rSubpQ =  rGlobal.m_subpQ;

    // vp = frame_queue_peek_last(&is->pictq);
    vp = rPictQ.lastFrame();
    if (vk_renderer) {
        vk_renderer_display(vk_renderer, vp->frame);
        return;
    }
    /*
    if (subtitle_st) {
        // if (frame_queue_nb_remaining(&is->subpq) > 0) {
        if (rSubpQ.size() > 0) {
            // sp = frame_queue_peek(&is->subpq);
            sp = rSubpQ.lastFrame();
            if (vp->pts >= sp->pts + ((float) sp->sub.start_display_time / 1000)) {
                if (!sp->uploaded) {
                    uint8_t* pixels[4];
                    int pitch[4];
                    int i;
                    if (!sp->width || !sp->height) {
                        sp->width = vp->width;
                        sp->height = vp->height;
                    }
                    if (realloc_texture(&sub_texture, SDL_PIXELFORMAT_ARGB8888, sp->width, sp->height, SDL_BLENDMODE_BLEND, 1) < 0)
                        return;

                    for (i = 0; i < sp->sub.num_rects; i++) {
                        AVSubtitleRect *sub_rect = sp->sub.rects[i];

                        sub_rect->x = av_clip(sub_rect->x, 0, sp->width );
                        sub_rect->y = av_clip(sub_rect->y, 0, sp->height);
                        sub_rect->w = av_clip(sub_rect->w, 0, sp->width  - sub_rect->x);
                        sub_rect->h = av_clip(sub_rect->h, 0, sp->height - sub_rect->y);

                        m_sub_convert_ctx = sws_getCachedContext(m_sub_convert_ctx,
                            sub_rect->w, sub_rect->h, AV_PIX_FMT_PAL8,
                            sub_rect->w, sub_rect->h, AV_PIX_FMT_BGRA,
                            0, NULL, NULL, NULL);
                        if (!m_sub_convert_ctx) {
                            av_log(NULL, AV_LOG_FATAL, "Cannot initialize the conversion context\n");
                            return;
                        }
                        if (!SDL_LockTexture(sub_texture, (SDL_Rect *)sub_rect, (void **)pixels, pitch)) {
                            sws_scale(m_sub_convert_ctx, (const uint8_t * const *)sub_rect->data, sub_rect->linesize,
                                      0, sub_rect->h, pixels, pitch);
                            SDL_UnlockTexture(sub_texture);
                        }
                    }
                    sp->uploaded = 1;
                }
            } else
                sp = NULL;
            rSubpQ.popFrame();
        }
    }
    */
    calculate_display_rect(&rect, xleft(), ytop(), width(), height(), vp->width, vp->height, vp->sar);
    set_sdl_yuv_conversion_mode(vp->frame);

    if (!vp->uploaded) {
        if (upload_texture(&vid_texture, vp->frame) < 0) {
            set_sdl_yuv_conversion_mode(NULL);
            return;
        }
        vp->uploaded = 1;
        vp->flip_v = vp->frame->linesize[0] < 0;
    }

    SDL_RenderCopyEx(renderer, vid_texture, NULL, &rect, 0, NULL, (SDL_RendererFlip)(vp->flip_v ? SDL_FLIP_VERTICAL : 0));
    set_sdl_yuv_conversion_mode(NULL);
    if (sp) {
#if USE_ONEPASS_SUBTITLE_RENDER
        SDL_RenderCopy(renderer, sub_texture, NULL, &rect);
#else
        int i;
        double xratio = (double)rect.w / (double)sp->width;
        double yratio = (double)rect.h / (double)sp->height;
        for (i = 0; i < sp->sub.num_rects; i++) {
            SDL_Rect *sub_rect = (SDL_Rect*)sp->sub.rects[i];
            SDL_Rect target = {.x = rect.x + sub_rect->x * xratio,
                               .y = rect.y + sub_rect->y * yratio,
                               .w = sub_rect->w * xratio,
                               .h = sub_rect->h * yratio};
            SDL_RenderCopy(renderer, sub_texture, sub_rect, &target);
        }
#endif
    }
}

int mainUserLogic::video_open(VideoState *is)
{
    int w,h;

    w = screen_width ? screen_width : default_width;
    h = screen_height ? screen_height : default_height;

    if (!window_title)
        window_title = input_filename;
    SDL_SetWindowTitle(window, window_title);

    SDL_SetWindowSize(window, w, h);
    SDL_SetWindowPosition(window, screen_left, screen_top);
    if (is_full_screen)
        SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_ShowWindow(window);
    setWidth(w);
    setHeight(h);
    //is->width  = w;
    //is->height = h;

    return 0;
}

/* display the current picture, if any */
void mainUserLogic::video_display(VideoState *is)
{
    auto& rGlobal = tSingleton<globalData>::single();
    if (!width())
        video_open(is);

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    if (rGlobal.haveAudioStream() && rGlobal.showMode() != VideoState::SHOW_MODE_VIDEO)
        video_audio_display(is);
    else if (rGlobal.haveVideoStream())
        cpp_video_image_display(is);
    SDL_RenderPresent(renderer);
}


void mainUserLogic::cpp_video_refresh(void *opaque, double *remaining_time)
{
    VideoState *is = (VideoState *)opaque;
    double time;

    auto& rGlobal = tSingleton<globalData>::single();
    // auto& rDecoder = rGlobal.vidDec;
    auto& rVidPackQ = rGlobal.vidPackQ;
    auto& rVidClk = rGlobal.vidClk;
    auto& rPictQ  = rGlobal.m_pictQ;
    auto& rSubpQ =  rGlobal.m_subpQ;
    auto& rAudioPackQ = rGlobal.m_audioPackQ;
    auto& rAudClk = rGlobal.m_audclk;
    auto& rSubPackQ = rGlobal.m_subPackQ;

    cppFrame *sp, *sp2;
    if (!rGlobal.paused() && cpp_get_master_sync_type(is) == AV_SYNC_EXTERNAL_CLOCK && rGlobal.realtime()) {
        /*check_external_clock_speed(is);*/
        cpp_check_external_clock_speed(is);
    }

    if (!display_disable && rGlobal.showMode() != VideoState::SHOW_MODE_VIDEO && rGlobal.haveAudioStream()) {
        time = av_gettime_relative() / 1000000.0;
        if (forceRefresh() || last_vis_time + rdftspeed < time) {
            video_display(is);
            last_vis_time = time;
        }
        *remaining_time = FFMIN(*remaining_time, last_vis_time + rdftspeed - time);
    }

    if (rGlobal.haveVideoStream()) {
retry:
        // if (frame_queue_nb_remaining(&is->pictq) == 0) {
        if (rPictQ.size() == 0) {
            // nothing to do, no picture to display in the queue
        } else {
            double last_duration, duration, delay;
            cppFrame *vp, *lastvp;

            /* dequeue the picture */
            // lastvp = frame_queue_peek_last(&is->pictq);
            lastvp = rPictQ.lastFrame();
            //vp = frame_queue_peek(&is->pictq);
            vp = rPictQ.curFrame();

            if (vp->serial != rVidPackQ.serial()) {
                //frame_queue_next(&is->pictq);
                rPictQ.popFrame();
                goto retry;
            }

            if (lastvp->serial != vp->serial)
                frame_timer = av_gettime_relative() / 1000000.0;

            if (rGlobal.paused())
                goto display;

            /* compute nominal last_duration */
            last_duration = vp_duration(is, lastvp, vp);
            delay = cpp_compute_target_delay(last_duration, is);

            time= av_gettime_relative()/1000000.0;
            if (time < frame_timer + delay) {
                *remaining_time = FFMIN(frame_timer + delay - time, *remaining_time);
                goto display;
            }

            frame_timer += delay;
            if (delay > 0 && time - frame_timer > AV_SYNC_THRESHOLD_MAX)
                frame_timer = time;

            // SDL_LockMutex(is->pictq.mutex);
            if (!isnan(vp->pts))
                update_video_pts(is, vp->pts, vp->serial);
            // SDL_UnlockMutex(is->pictq.mutex);

            // if (frame_queue_nb_remaining(&is->pictq) > 1) {
            if (rPictQ.size() > 1) {
                // Frame *nextvp = frame_queue_peek_next(&is->pictq);
                auto nextvp = rPictQ.nextFrame();
                duration = vp_duration(is, vp, nextvp);
                if(!step() && (framedrop>0 || (framedrop && cpp_get_master_sync_type(is) != AV_SYNC_VIDEO_MASTER)) && time > frame_timer + duration){
                    frame_drops_late++;
                    // frame_queue_next(&is->pictq);
                    rPictQ.popFrame();
                    goto retry;
                }
            }
            /*
            if (subtitle_st) {
                // while (frame_queue_nb_remaining(&is->subpq) > 0) {
                while (rSubpQ.size() > 0) {
                    // sp = frame_queue_peek(&is->subpq);
                    sp = rSubpQ.curFrame ();
                    //if (frame_queue_nb_remaining(&is->subpq) > 1)
                        //sp2 = frame_queue_peek_next(&is->subpq);
                    //else
                        //sp2 = NULL;
                    sp2 = rSubpQ.nextFrame();

                    if (sp->serial != rSubPackQ.serial()
                            // || (is->vidclk.pts > (sp->pts + ((float) sp->sub.end_display_time / 1000)))
                            // || (sp2 && is->vidclk.pts > (sp2->pts + ((float) sp2->sub.start_display_time / 1000))))
                            || (rVidClk.pts() > (sp->pts + ((float) sp->sub.end_display_time / 1000)))
                            || (sp2 && rVidClk.pts() > (sp2->pts + ((float) sp2->sub.start_display_time / 1000))))
                    {
                        if (sp->uploaded) {
                            int i;
                            for (i = 0; i < sp->sub.num_rects; i++) {
                                AVSubtitleRect *sub_rect = sp->sub.rects[i];
                                uint8_t *pixels;
                                int pitch, j;

                                if (!SDL_LockTexture(sub_texture, (SDL_Rect *)sub_rect, (void **)&pixels, &pitch)) {
                                    for (j = 0; j < sub_rect->h; j++, pixels += pitch)
                                        memset(pixels, 0, sub_rect->w << 2);
                                    SDL_UnlockTexture(sub_texture);
                                }
                            }
                        }
                        // frame_queue_next(&is->subpq);
                        rSubpQ.popFrame();
                    } else {
                        break;
                    }
                }
            }
            */
            // frame_queue_next(&is->pictq);
            rPictQ.popFrame();
            //is->force_refresh = 1;
            setForceRefresh (true);
            if (step() && !rGlobal.paused())
                cpp_stream_toggle_pause(is);
        }
display:
        /* display picture */
        // if (!display_disable && is->force_refresh && is->show_mode == VideoState::SHOW_MODE_VIDEO && is->pictq.rindex_shown)
        if (!display_disable && forceRefresh() && rGlobal.showMode() == VideoState::SHOW_MODE_VIDEO && rPictQ.haveLastFrame())
            video_display(is);
    }
    // is->force_refresh = 0;
    setForceRefresh(false);
    if (show_status) {
        AVBPrint buf;
        static int64_t last_time;
        int64_t cur_time;
        int aqsize, vqsize, sqsize;
        double av_diff;

        cur_time = av_gettime_relative();
        if (!last_time || (cur_time - last_time) >= 30000) {
            aqsize = 0;
            vqsize = 0;
            sqsize = 0;
            if (rGlobal.haveAudioStream())
                aqsize = rAudioPackQ.size(); // is->audioq.size;
            if (rGlobal.haveVideoStream())
                vqsize = rVidPackQ.size();
            /*
            if (subtitle_st)
                sqsize = rSubPackQ.size();
                */
            av_diff = 0;
            if (rGlobal.haveAudioStream() && rGlobal.haveVideoStream()) {
                // av_diff = get_clock(&is->audclk) - get_clock(&is->vidclk);
                av_diff = rAudClk.getClock () - rVidClk.getClock ();
            }
            else if (rGlobal.haveVideoStream()) {
                // av_diff = cpp_get_master_clock(is) - get_clock(&is->vidclk);
                av_diff = cpp_get_master_clock(is) - rVidClk.getClock();
            }
            else if (rGlobal.haveAudioStream())
                av_diff = cpp_get_master_clock(is) - rAudClk.getClock ();

            av_bprint_init(&buf, 0, AV_BPRINT_SIZE_AUTOMATIC);
            av_bprintf(&buf,
                      "%7.2f %s:%7.3f fd=%4d aq=%5dKB vq=%5dKB sq=%5dB \r",
                      cpp_get_master_clock(is),
                      (rGlobal.haveAudioStream() && rGlobal.haveVideoStream()) ? "A-V" : (rGlobal.haveVideoStream() ? "M-V" : (rGlobal.haveAudioStream() ? "M-A" : "   ")),
                      av_diff,
                      rGlobal.frame_drops_early() + frame_drops_late,
                      aqsize / 1024,
                      vqsize / 1024,
                      sqsize);

            if (show_status == 1 && AV_LOG_INFO > av_log_get_level())
                fprintf(stderr, "%s", buf.str);
            else
                av_log(NULL, AV_LOG_INFO, "%s", buf.str);

            fflush(stderr);
            av_bprint_finalize(&buf, NULL);

            last_time = cur_time;
        }
    }
}

void mainUserLogic::refresh_loop_wait_event(VideoState *is, SDL_Event *event) {
    double remaining_time = 0.0;
    auto& rGlobal = tSingleton<globalData>::single();

    SDL_PumpEvents();
    while (!SDL_PeepEvents(event, 1, SDL_GETEVENT, SDL_FIRSTEVENT, SDL_LASTEVENT)) {
        if (!cursor_hidden && av_gettime_relative() - cursor_last_shown > CURSOR_HIDE_DELAY) {
            SDL_ShowCursor(0);
            cursor_hidden = 1;
        }
        if (remaining_time > 0.0)
            av_usleep((int64_t)(remaining_time * 1000000.0));
        remaining_time = REFRESH_RATE;
        if (rGlobal.showMode() != VideoState::SHOW_MODE_NONE && (!rGlobal.paused() || forceRefresh()))
            cpp_video_refresh(is, &remaining_time);
        SDL_PumpEvents();
    }
}


int mainUserLogic::ffplay_event_loop()
{
    auto& rGlobal = tSingleton<globalData>::single();
    auto cur_stream = getVideoState();
    SDL_Event event;
    double incr, pos, frac;
    int nRet = 0;
    auto ic = rGlobal.getIc();
    /*for (;;) {*/
    do {
        if (mainState_OK != state())[[unlikely]] {
            break;
        }
        double x;
        refresh_loop_wait_event(cur_stream, &event);
        switch (event.type) {
        case SDL_KEYDOWN:
            if (exit_on_keydown || event.key.keysym.sym == SDLK_ESCAPE || event.key.keysym.sym == SDLK_q) {
                /* do_exit(cur_stream); */
                nRet = 1;
                break;
            }
            // If we don't yet have a window, skip all key events, because read_thread might still be initializing...
            if (!width())
                continue;
            switch (event.key.keysym.sym) {
            case SDLK_f:
                toggle_full_screen(cur_stream);
                // cur_stream->force_refresh = 1;
                setForceRefresh(true);
                break;
            case SDLK_p:
            case SDLK_SPACE:
                toggle_pause(cur_stream);
                break;
            case SDLK_m:
                toggle_mute(cur_stream);
                break;
            case SDLK_KP_MULTIPLY:
            case SDLK_0:
                update_volume(cur_stream, 1, SDL_VOLUME_STEP);
                break;
            case SDLK_KP_DIVIDE:
            case SDLK_9:
                update_volume(cur_stream, -1, SDL_VOLUME_STEP);
                break;
            case SDLK_s: // S: Step to next frame
                step_to_next_frame(cur_stream);
                break;
            case SDLK_a:
                /*stream_cycle_channel(cur_stream, AVMEDIA_TYPE_AUDIO);*/
                break;
            case SDLK_v:
                /*stream_cycle_channel(cur_stream, AVMEDIA_TYPE_VIDEO);*/
                break;
            case SDLK_c:
                /*stream_cycle_channel(cur_stream, AVMEDIA_TYPE_VIDEO);
                stream_cycle_channel(cur_stream, AVMEDIA_TYPE_AUDIO);
                stream_cycle_channel(cur_stream, AVMEDIA_TYPE_SUBTITLE);
                */
                break;
            case SDLK_t:
                /*stream_cycle_channel(cur_stream, AVMEDIA_TYPE_SUBTITLE);*/
                break;
            case SDLK_w:
                {
                    auto vIdx = rGlobal.vfilterIdx();
                if (rGlobal.showMode() == VideoState::SHOW_MODE_VIDEO && vIdx < nb_vfilters - 1) {
                    if (++vIdx >= nb_vfilters) {
                        vIdx = 0;
                    }
                    rGlobal.setVfilterIdx(vIdx);
                } else {
                    rGlobal.setVfilterIdx(0);
                    //cur_stream->vfilter_idx = 0;
                    toggle_audio_display();
                }
                }
                break;
            case SDLK_PAGEUP:
                if (ic->nb_chapters <= 1) {
                    incr = 600.0;
                    goto do_seek;
                }
                seek_chapter(cur_stream, 1);
                break;
            case SDLK_PAGEDOWN:
                if (ic->nb_chapters <= 1) {
                    incr = -600.0;
                    goto do_seek;
                }
                seek_chapter(cur_stream, -1);
                break;
            case SDLK_LEFT:
                incr = seek_interval ? -seek_interval : -10.0;
                goto do_seek;
            case SDLK_RIGHT:
                incr = seek_interval ? seek_interval : 10.0;
                goto do_seek;
            case SDLK_UP:
                incr = 60.0;
                goto do_seek;
            case SDLK_DOWN:
                incr = -60.0;
            do_seek:
                    if (seek_by_bytes) {
                        pos = -1;
                        if (pos < 0 && rGlobal.videoStream() >= 0)
                            pos = cpp_video_frame_queue_last_pos();
                        if (pos < 0 && rGlobal.audioStream() >= 0) {
                            pos = cpp_audio_frame_queue_last_pos ();
                            /*pos = frame_queue_last_pos(&cur_stream->sampq);*/
                        }
                        if (pos < 0)
                            pos = avio_tell(ic->pb);
                        if (ic->bit_rate)
                            incr *= ic->bit_rate / 8.0;
                        else
                            incr *= 180000.0;
                        pos += incr;
                        stream_seek(cur_stream, pos, incr, 1);
                    } else {
                        pos = cpp_get_master_clock(cur_stream);
                        if (isnan(pos))
                            pos = uiPlayPos ();//(double)cur_stream->seek_pos / AV_TIME_BASE;
                        pos += incr;
                        if (ic->start_time != AV_NOPTS_VALUE && pos < ic->start_time / (double)AV_TIME_BASE)
                            pos = ic->start_time / (double)AV_TIME_BASE;
                        stream_seek(cur_stream, (int64_t)(pos * AV_TIME_BASE), (int64_t)(incr * AV_TIME_BASE), 0);
                    }
                break;
            default:
                break;
            }
            break;
        case SDL_MOUSEBUTTONDOWN:
            if (exit_on_mousedown) {
                /*do_exit(cur_stream);*/
                nRet = 1;
                break;
            }
            if (event.button.button == SDL_BUTTON_LEFT) {
                static int64_t last_mouse_left_click = 0;
                if (av_gettime_relative() - last_mouse_left_click <= 500000) {
                    toggle_full_screen(cur_stream);
                    // cur_stream->force_refresh = 1;
                    setForceRefresh(true);
                    last_mouse_left_click = 0;
                } else {
                    last_mouse_left_click = av_gettime_relative();
                }
            }
        case SDL_MOUSEMOTION:
            if (cursor_hidden) {
                SDL_ShowCursor(1);
                cursor_hidden = 0;
            }
            cursor_last_shown = av_gettime_relative();
            if (event.type == SDL_MOUSEBUTTONDOWN) {
                if (event.button.button != SDL_BUTTON_RIGHT)
                    break;
                x = event.button.x;
            } else {
                if (!(event.motion.state & SDL_BUTTON_RMASK))
                    break;
                x = event.motion.x;
            }
                if (seek_by_bytes || ic->duration <= 0) {
                    uint64_t size =  avio_size(ic->pb);
                    stream_seek(cur_stream, size*x/width(), 0, 1);
                } else {
                    int64_t ts;
                    int ns, hh, mm, ss;
                    int tns, thh, tmm, tss;
                    tns  = ic->duration / 1000000LL;
                    thh  = tns / 3600;
                    tmm  = (tns % 3600) / 60;
                    tss  = (tns % 60);
                    frac = x / width();
                    ns   = frac * tns;
                    hh   = ns / 3600;
                    mm   = (ns % 3600) / 60;
                    ss   = (ns % 60);
                    av_log(NULL, AV_LOG_INFO,
                           "Seek to %2.0f%% (%2d:%02d:%02d) of total duration (%2d:%02d:%02d)       \n", frac*100,
                            hh, mm, ss, thh, tmm, tss);
                    ts = frac * ic->duration;
                    if (ic->start_time != AV_NOPTS_VALUE)
                        ts += ic->start_time;
                    stream_seek(cur_stream, ts, 0, 0);
                }
            break;
        case SDL_WINDOWEVENT:
            switch (event.window.event) {
                case SDL_WINDOWEVENT_SIZE_CHANGED:
                    setWidth(event.window.data1);
                    setHeight(event.window.data2);
                    screen_width  = event.window.data1;
                    screen_height = event.window.data2;
                    if (vis_texture) {
                        SDL_DestroyTexture(vis_texture);
                        vis_texture = nullptr;
                    }
                    if (vk_renderer)
                        vk_renderer_resize(vk_renderer, screen_width, screen_height);
                case SDL_WINDOWEVENT_EXPOSED:
                    // cur_stream->force_refresh = 1;
                    setForceRefresh(true);
            }
            break;
        case SDL_QUIT:
        case FF_QUIT_EVENT:
            /* do_exit(cur_stream); */
            nRet = 1;
            break;
        default:
            break;
        }
    } while(0);
    return nRet;
}

bool  mainUserLogic:: forceRefresh ()
{
    return m_forceRefresh;
}

void  mainUserLogic:: setForceRefresh (bool v)
{
    m_forceRefresh = v;
}

logicWorker& mainUserLogic:: worker()
{
    return getServer();
}

int  mainUserLogic:: width ()
{
    return m_width;
}

void  mainUserLogic:: setWidth (int v)
{
    m_width = v;
}

int  mainUserLogic:: height ()
{
    return m_height;
}

void  mainUserLogic:: setHeight (int v)
{
    m_height = v;
}

int  mainUserLogic:: xleft ()
{
    return m_xleft;
}

void  mainUserLogic:: setXleft (int v)
{
    m_xleft = v;
}

int  mainUserLogic:: ytop ()
{
    return m_ytop;
}

void  mainUserLogic:: setYtop (int v)
{
    m_ytop = v;
}


int  mainUserLogic:: xpos ()
{
    return m_xpos;
}

void  mainUserLogic:: setXpos (int v)
{
    m_xpos = v;
}

int  mainUserLogic:: step ()
{
    return m_step;
}

void  mainUserLogic:: setStep (int v)
{
    m_step = v;
}

double  mainUserLogic:: max_frame_duration ()
{
    return m_max_frame_duration;
}

void  mainUserLogic:: setMax_frame_duration (double v)
{
    m_max_frame_duration = v;
}

int  mainUserLogic:: audioChannels ()
{
    return m_audioChannels;
}

void  mainUserLogic:: setAudioChannels (int v)
{
    m_audioChannels = v;
}

int  mainUserLogic:: audioFreq ()
{
    return m_audioFreq;
}

void  mainUserLogic:: setAudioFreq (int v)
{
    m_audioFreq = v;
}

double  mainUserLogic:: uiPlayPos ()
{
    return m_uiPlayPos;
}

void  mainUserLogic:: setUiPlayPos (double v)
{
    m_uiPlayPos = v;
}

void  mainUserLogic:: stream_seek(VideoState *is, int64_t pos, int64_t rel, int by_bytes)
{
    seekPosAskMsg ask;
    auto pAsk = ask.pack();
    pAsk->m_pos = pos;

    double dpos = (double)pos / AV_TIME_BASE;
    setUiPlayPos(dpos);
    pAsk->m_seekRel = rel;
    pAsk->m_seekFlags = 0;
    if (by_bytes) {
        pAsk->m_seekFlags |= AVSEEK_FLAG_BYTE;
    }
    getServer().sendMsg(ask);
}


AVFormatContext* mainUserLogic:: getIc()
{
    return m_ic;
}

void   mainUserLogic:: setIc(AVFormatContext* ic)
{
    m_ic - ic;
}

/*
void mainUserLogic:: subNeetUpdateNum()
{
    do {
        if(mainState_waitInitUpdate != state()) {
            break;
        }
        m_neetUpdateNum--;
        if(m_neetUpdateNum <= 0) {
            setState(mainState_OK);
        }
    } while (0);
}
*/
