#include "decoTh.h"
#include "decoThUserLogic.h"
#include "gLog.h"
#include "cppCom.h"
#include "tSingleton.h"
#include "hPlayerConfig.h"
#include "playerDataRpc.h"
#include "loopHandleS.h"
#include "myAssert.h"

extern "C"
{
void cpp_check_external_clock_speed() {
    auto& rGlobal = tSingleton<globalData>::single();
    auto& rVidPackQ = rGlobal.vidPackQ;
    auto& rAudioPackQ = rGlobal.m_audioPackQ;
    auto& rExtclk = rGlobal.m_extclk;
    auto vSize = rVidPackQ.size();
    auto aSize = rAudioPackQ.size();
   if (rGlobal.videoStream() >= 0 && vSize <= EXTERNAL_CLOCK_MIN_FRAMES ||
       rGlobal.audioStream() >= 0 && aSize <= EXTERNAL_CLOCK_MIN_FRAMES) {
       rExtclk.setClockSpeed(FFMAX(EXTERNAL_CLOCK_SPEED_MIN, rExtclk.speed() - EXTERNAL_CLOCK_SPEED_STEP));
   } else if ((rGlobal.videoStream() < 0 || vSize > EXTERNAL_CLOCK_MAX_FRAMES) &&
              (rGlobal.audioStream() < 0 || aSize > EXTERNAL_CLOCK_MAX_FRAMES)) {
       rExtclk.setClockSpeed(FFMIN(EXTERNAL_CLOCK_SPEED_MAX, rExtclk.speed() + EXTERNAL_CLOCK_SPEED_STEP));
   } else {
       double speed = rExtclk.speed();
       if (speed != 1.0) {
           rExtclk.setClockSpeed(speed + EXTERNAL_CLOCK_SPEED_STEP * (1.0 - speed) / fabs(1.0 - speed));
       }
   }
}

}

decoThUserLogic::decoThUserLogic (decoTh& rServer):m_rdecoTh(rServer)
{
}

int decoThUserLogic::onLoopBegin()
{
    int nRet = 0;
    do {
    } while (0);
    return nRet;
}

int decoThUserLogic::onLoopFrame()
{
    int nRet = 0;
    auto& rGlobal = tSingleton<globalData>::single();
    auto& rDecoder = rGlobal.vidDec;
    auto& rVidPackQ = rGlobal.vidPackQ;
    auto& rAudDec = rGlobal.m_audDec;
    auto& rPictQ = rGlobal.m_pictQ;
    auto& rSampQ = rGlobal.m_sampQ;
    auto& rSubPackQ = rGlobal.m_subPackQ;
    auto& rAudioPackQ = rGlobal.m_audioPackQ;
    auto& rExtclk = rGlobal.m_extclk;

    double beginPoint = 0;
    do {
        auto thisState = state ();
        if (readState_mainNotInit == thisState || readState_waitPlay == thisState || readState_waiteSubExit == thisState || readState_willExit == thisState) [[unlikely]]{
            break;
        }
        if (readState_thisNeetInit == thisState) [[unlikely]]{
            nRet = initThis ();
            if (procPacketFunRetType_exitNow & nRet || procPacketFunRetType_exitAfterLoop & nRet) [[unlikely]]{
                break;
            }
            setState (readState_waitPlay);
        }
        if (rGlobal.abort())  [[unlikely]]{
            nRet = procPacketFunRetType_exitNow;
            break;
        }
        auto& ic = m_ic;
        int& ret = m_ret;
        auto& pkt = m_pkt;

        // beginPoint = av_gettime_relative() / 1000000.0;
#if CONFIG_RTSP_DEMUXER || CONFIG_MMSH_PROTOCOL
        if (pausedCache() &&
                (!strcmp(ic->iformat->name, "rtsp") ||
                 (ic->pb && !strncmp(input_filename, "mmsh:", 5)))) {
            /* wait 10 ms to avoid trying to get another packet */
            /* XXX: horrible */
            SDL_Delay(10);
            break;
        }
#endif
        
        if (queue_attachments_req) {
            if (rGlobal.haveVideoStream() && m_disposition & AV_DISPOSITION_ATTACHED_PIC) {
                if ((ret = av_packet_ref(pkt, m_attached_pic)) < 0) {
                    rGlobal.setAbort(true);
                    break;
                }
                auto bC = rVidPackQ.procLastUnpushPack();
                if (!bC) {
                    break;
                }
                rVidPackQ.pushPack (pkt);
            }
            queue_attachments_req = 0;
        }

        /* if the queue are full, no need to read more */
        if (infinite_buffer<1 &&
              (rAudioPackQ.size() + rVidPackQ.size() + rSubPackQ.size() > MAX_QUEUE_SIZE
            || (!rAudioPackQ.mabeNeetPush()  &&
                !rVidPackQ.mabeNeetPush ()))) {
            break;
        }
        if (!pausedCache()&&
            (!rGlobal.haveAudioStream () || (rAudDec.finished == rAudioPackQ.serial() && rSampQ.size() == 0)) &&
            (!rGlobal.haveVideoStream() || (rDecoder.finished == rVidPackQ.serial() && rPictQ.size() == 0))) {
            if (loop != 1 && (!loop || --loop)) {
            } else if (autoexit) {
                ret = AVERROR_EOF;
                rGlobal.setAbort(true);
                break;
            }
        }
        auto bC = rVidPackQ.procLastUnpushPack();
        if (!bC) {
            break;
        }
        bC = rAudioPackQ.procLastUnpushPack();
        if (!bC) {
            break;
        }

        beginPoint = av_gettime_relative() / 1000000.0;
        ret = av_read_frame(ic, pkt);
        double endPoint = av_gettime_relative() / 1000000.0;
        auto subSetp = endPoint - beginPoint;
        static double setpAll = 0;
        static udword allFrame = 0;
        setpAll += subSetp;
        allFrame++;
        auto avSetp = setpAll / allFrame;
        if(!(allFrame%1024)) {
            // gInfo("avSetp is : "<<avSetp);
        }

        if (ret < 0) {
            if ((ret == AVERROR_EOF || avio_feof(ic->pb))/* && !is->eof*/) {
            }
            if (ic->pb && ic->pb->error) {
                if (autoexit) {
                    rGlobal.setAbort(true);
                }
                break;
            }
            break;
        } else {
        }
        auto start_time = rGlobal.startTime ();
        /* check if packet is in play range specified by user, then queue, otherwise discard */
        auto stream_start_time = ic->streams[pkt->stream_index]->start_time;
        auto pkt_ts = pkt->pts == AV_NOPTS_VALUE ? pkt->dts : pkt->pts;
        auto pkt_in_play_range = duration == AV_NOPTS_VALUE ||
                (pkt_ts - (stream_start_time != AV_NOPTS_VALUE ? stream_start_time : 0)) *
                av_q2d(ic->streams[pkt->stream_index]->time_base) -
                (double)(start_time != AV_NOPTS_VALUE ? start_time : 0) / 1000000
                <= ((double)duration / 1000000);
        if (pkt->stream_index == rGlobal.audioStream() && pkt_in_play_range) {
            rAudioPackQ.pushPack (pkt);
        } else if (pkt->stream_index == rGlobal.videoStream() && pkt_in_play_range
                   && !(m_disposition & AV_DISPOSITION_ATTACHED_PIC)) {
            rVidPackQ.pushPack (pkt);
        } else if (pkt->stream_index == rGlobal.subtitleStream() && pkt_in_play_range) {
            rSubPackQ.pushPack (pkt);
        } else {
            av_packet_unref(pkt);
        }

        ret = 0;
        /*
        double endPoint = av_gettime_relative() / 1000000.0;
        auto subSetp = endPoint - beginPoint;
        static double setpAll = 0;
        static udword allFrame = 0;
        setpAll += subSetp;
        allFrame++;
        auto avSetp = setpAll / allFrame;
        if(!(allFrame%25)) {
            gInfo("avSetp is : "<<avSetp);
        }
        */
    } while (0);

    return nRet;
}

int decoThUserLogic::onLoopEnd()
{
    int nRet = 0;
    do {
        clean();
        m_attached_pic = nullptr;
    } while (0);
    return nRet;
}

static int decode_interrupt_cb(void *ctx)
{
    auto& rGlobal = tSingleton<globalData>::single();
    return rGlobal.abort();
}

static int is_realtime(AVFormatContext *s)
{
    if(   !strcmp(s->iformat->name, "rtp")
       || !strcmp(s->iformat->name, "rtsp")
       || !strcmp(s->iformat->name, "sdp")
    )
        return 1;

    if(s->pb && (   !strncmp(s->url, "rtp:", 4)
                 || !strncmp(s->url, "udp:", 4)
                )
    )
        return 1;
    return 0;
}

int  decoThUserLogic:: initThis()
{
    int  nRet = 0;
    const auto& rConfig = tSingleton<hPlayerConfig>::single();

    do {
        auto& rGlobal = tSingleton<globalData>::single();
        auto& ic = m_ic;
        int& ret = m_ret;
        auto& pkt = m_pkt;
        // auto&  wait_mutex = m_wait_mutex;

        int err, i;
        int st_index[AVMEDIA_TYPE_NB];
        int64_t stream_start_time;
        int pkt_in_play_range = 0;
        const AVDictionaryEntry *t;

        int scan_all_pmts_set = 0;
        int64_t pkt_ts;

        memset(st_index, -1, sizeof(st_index));
        // is->eof = 0;

        pkt = av_packet_alloc();
        if (!pkt) {
            av_log(NULL, AV_LOG_FATAL, "Could not allocate packet.\n");
            ret = AVERROR(ENOMEM);
            //goto fail;
            nRet = procPacketFunRetType_exitNow;
            break;
        }
        ic = avformat_alloc_context();
        if (!ic) {
            av_log(NULL, AV_LOG_FATAL, "Could not allocate context.\n");
            ret = AVERROR(ENOMEM);
            //goto fail;
            nRet = procPacketFunRetType_exitNow;
            break;
        }
        ic->interrupt_callback.callback = decode_interrupt_cb;
        ic->interrupt_callback.opaque = this;
        if (!av_dict_get(format_opts, "scan_all_pmts", NULL, AV_DICT_MATCH_CASE)) {
            av_dict_set(&format_opts, "scan_all_pmts", "1", AV_DICT_DONT_OVERWRITE);
            scan_all_pmts_set = 1;
        }
        const AVInputFormat*file_iformat {nullptr};
        auto arg = rConfig.iformat();
        if(arg){
            file_iformat = av_find_input_format(arg);
        }
        err = avformat_open_input(&ic, rGlobal.fileName(), file_iformat, &format_opts);
        if (err < 0) {
            print_error(rGlobal.fileName(), err);
            ret = -1;
            nRet = procPacketFunRetType_exitNow;
            break;
        }
        if (scan_all_pmts_set)
            av_dict_set(&format_opts, "scan_all_pmts", NULL, AV_DICT_MATCH_CASE);
        remove_avoptions(&format_opts, codec_opts);

        ret = check_avoptions(format_opts);
        if (ret < 0) {
            nRet = procPacketFunRetType_exitNow;
            break;
        }
        rGlobal.setIc(ic); //is->pic = ic;

        if (genpts)
            ic->flags |= AVFMT_FLAG_GENPTS;

        if (find_stream_info) {
            AVDictionary **opts;
            int orig_nb_streams = ic->nb_streams;

            err = setup_find_stream_info_opts(ic, codec_opts, &opts);
            if (err < 0) {
                av_log(NULL, AV_LOG_ERROR,
                        "Error setting up avformat_find_stream_info() options\n");
                ret = err;
                //goto fail;
                nRet = procPacketFunRetType_exitNow;
                break;
            }

            err = avformat_find_stream_info(ic, opts);

            for (i = 0; i < orig_nb_streams; i++)
                av_dict_free(&opts[i]);
            av_freep(&opts);

            if (err < 0) {
                av_log(NULL, AV_LOG_WARNING,
                        "%s: could not find codec parameters\n", rGlobal.fileName());
                ret = -1;
                //goto fail;
                nRet = procPacketFunRetType_exitNow;
                break;
            }
        }

        if (ic->pb)
            ic->pb->eof_reached = 0; // FIXME hack, ffplay maybe should not use avio_feof() to test for the end

        if (seek_by_bytes < 0)
            seek_by_bytes = !(ic->iformat->flags & AVFMT_NO_BYTE_SEEK) &&
                !!(ic->iformat->flags & AVFMT_TS_DISCONT) &&
                strcmp("ogg", ic->iformat->name);

        if (!window_title && (t = av_dict_get(ic->metadata, "title", NULL, 0)))
            window_title = av_asprintf("%s - %s", t->value, input_filename);
        auto start_time = rGlobal.startTime ();
        /* if seeking requested, we execute it */
        if (start_time != AV_NOPTS_VALUE) {
            int64_t timestamp;

            timestamp = start_time;
            /* add the stream start time */
            if (ic->start_time != AV_NOPTS_VALUE)
                timestamp += ic->start_time;
            ret = avformat_seek_file(ic, -1, INT64_MIN, timestamp, INT64_MAX, 0);
            if (ret < 0) {
                av_log(NULL, AV_LOG_WARNING, "%s: could not seek to position %0.3f\n",
                        rGlobal.fileName(), (double)timestamp / AV_TIME_BASE);
            }
        }

        auto rt = is_realtime(ic);
        rGlobal.setRealtime(rt);
        if (show_status)
            av_dump_format(ic, 0, rGlobal.fileName(), 0);

        for (i = 0; i < ic->nb_streams; i++) {
            AVStream *st = ic->streams[i];
            enum AVMediaType type = st->codecpar->codec_type;
            st->discard = AVDISCARD_ALL;
            if (type >= 0 && wanted_stream_spec[type] && st_index[type] == -1)
                if (avformat_match_stream_specifier(ic, st, wanted_stream_spec[type]) > 0)
                    st_index[type] = i;
        }
        for (i = 0; i < AVMEDIA_TYPE_NB; i++) {
            if (wanted_stream_spec[i] && st_index[i] == -1) {
                av_log(NULL, AV_LOG_ERROR, "Stream specifier %s does not match any %s stream\n", wanted_stream_spec[i], av_get_media_type_string((AVMediaType)i));
                st_index[i] = INT_MAX;
            }
        }

        if (!rGlobal.videoDisable())
            st_index[AVMEDIA_TYPE_VIDEO] =
                av_find_best_stream(ic, AVMEDIA_TYPE_VIDEO,
                        st_index[AVMEDIA_TYPE_VIDEO], -1, NULL, 0);
        if (!rConfig.audioDisable())
            st_index[AVMEDIA_TYPE_AUDIO] =
                av_find_best_stream(ic, AVMEDIA_TYPE_AUDIO,
                        st_index[AVMEDIA_TYPE_AUDIO],
                        st_index[AVMEDIA_TYPE_VIDEO],
                        NULL, 0);
        if (!rGlobal.videoDisable() && !rConfig.subtitleDisable())
            st_index[AVMEDIA_TYPE_SUBTITLE] =
                av_find_best_stream(ic, AVMEDIA_TYPE_SUBTITLE,
                        st_index[AVMEDIA_TYPE_SUBTITLE],
                        (st_index[AVMEDIA_TYPE_AUDIO] >= 0 ?
                         st_index[AVMEDIA_TYPE_AUDIO] :
                         st_index[AVMEDIA_TYPE_VIDEO]),
                        NULL, 0);
        rGlobal.setShowMode (show_mode);
        if (st_index[AVMEDIA_TYPE_VIDEO] >= 0) {
            AVStream *st = ic->streams[st_index[AVMEDIA_TYPE_VIDEO]];
            AVCodecParameters *codecpar = st->codecpar;
            AVRational sar = av_guess_sample_aspect_ratio(ic, st, NULL);
            if (codecpar->width)
                set_default_window_size(codecpar->width, codecpar->height, sar);
        }

        ret = -1;
        if (st_index[AVMEDIA_TYPE_VIDEO] >= 0) {
            // ret = cpp_stream_component_open_base(st_index[AVMEDIA_TYPE_VIDEO]);
            initvideoDecAskMsg msg;
            auto p = msg.pack();
            p->m_streamIndex = st_index[AVMEDIA_TYPE_VIDEO];
            p->m_audioStreamIndex = st_index[AVMEDIA_TYPE_AUDIO];
            p->m_ic = (uqword)ic;
            getServer().sendMsg(msg);

            queue_attachments_req = 1;
        }
        myAssert(st_index[AVMEDIA_TYPE_SUBTITLE] < 0);
        if (infinite_buffer < 0 && rGlobal.realtime()) {
            infinite_buffer = 1;
        }
    } while (0);
    return nRet;
}

decoThUserLogic::readState   decoThUserLogic:: state ()
{
    return m_readState;
}

void   decoThUserLogic:: setState(readState  st)
{
    m_readState = st;
}

void decoThUserLogic:: clean()
{
    do {
        if (m_ic) {
            m_ic = nullptr;
            // avformat_close_input(&m_ic);
        }
        av_packet_free(&m_pkt);
        if (m_ret != 0) {
            SDL_Event event;
            event.type = FF_QUIT_EVENT;
            event.user.data1 = nullptr;//is;
            SDL_PushEvent(&event);
            m_ret = 0;
        }
        
    } while (0);
}

void cpp_decoder_destroy(cppDecoder& rD)
{
}

bool  decoThUserLogic:: pausedCache ()
{
    return m_pausedCache;
}

void  decoThUserLogic:: setPausedCache (bool v)
{
    m_pausedCache = v;
}

logicWorker& decoThUserLogic:: worker()
{
    return getServer();
}

AVFormatContext*  decoThUserLogic:: getIc()
{
    return m_ic;
}

AVPacket*  decoThUserLogic:: attached_pic ()
{
    return m_attached_pic;
}

void  decoThUserLogic:: setAttached_pic (AVPacket* v)
{
    m_attached_pic = v;
}

int  decoThUserLogic:: disposition ()
{
    return m_disposition;
}

void  decoThUserLogic:: setDisposition (int v)
{
    m_disposition = v;
}

