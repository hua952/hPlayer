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
    // #include "ffplayCom.h"

void cpp_check_external_clock_speed(VideoState *is) {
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

/* open a given stream. Return 0 if OK */
/*
int  decoThUserLogic:: cpp_stream_component_open_base(int stream_index)
{
    VideoState *is = getVideoState();
    logicWorker& rWork = worker();
    AVFormatContext *ic = is->ic;
    AVCodecContext *avctx;
    const AVCodec *codec;
    const char *forced_codec_name = NULL;
    AVDictionary *opts = NULL;
    int sample_rate;
    AVChannelLayout ch_layout = { 0 };
    int ret = 0;
    int stream_lowres = lowres;
    auto& rGlobal = tSingleton<globalData>::single();
    auto& rAudioPackQ = rGlobal.m_audioPackQ;
    auto& rAudDec = rGlobal.m_audDec;

    if (stream_index < 0 || stream_index >= ic->nb_streams)
        return -1;

    avctx = avcodec_alloc_context3(NULL);
    if (!avctx)
        return AVERROR(ENOMEM);

    ret = avcodec_parameters_to_context(avctx, ic->streams[stream_index]->codecpar);
    if (ret < 0)
        goto fail;
    avctx->pkt_timebase = ic->streams[stream_index]->time_base;

    codec = avcodec_find_decoder(avctx->codec_id);

    switch(avctx->codec_type){
        case AVMEDIA_TYPE_SUBTITLE:
            // is->last_subtitle_stream = stream_index;
            forced_codec_name = subtitle_codec_name;
            break;
        case AVMEDIA_TYPE_VIDEO   :
            // is->last_video_stream    = stream_index;
            forced_codec_name =    video_codec_name;
            break;
    }
    if (forced_codec_name)
        codec = avcodec_find_decoder_by_name(forced_codec_name);
    if (!codec) {
        if (forced_codec_name) av_log(NULL, AV_LOG_WARNING,
                                      "No codec could be found with name '%s'\n", forced_codec_name);
        else                   av_log(NULL, AV_LOG_WARNING,
                                      "No decoder could be found for codec %s\n", avcodec_get_name(avctx->codec_id));
        ret = AVERROR(EINVAL);
        goto fail;
    }

    avctx->codec_id = codec->id;
    if (stream_lowres > codec->max_lowres) {
        av_log(avctx, AV_LOG_WARNING, "The maximum value for lowres supported by the decoder is %d\n",
                codec->max_lowres);
        stream_lowres = codec->max_lowres;
    }
    avctx->lowres = stream_lowres;

    if (fast)
        avctx->flags2 |= AV_CODEC_FLAG2_FAST;

    ret = filter_codec_opts(codec_opts, avctx->codec_id, ic,
                            ic->streams[stream_index], codec, &opts, NULL);
    if (ret < 0)
        goto fail;

    if (!av_dict_get(opts, "threads", NULL, 0))
        av_dict_set(&opts, "threads", "auto", 0);
    if (stream_lowres)
        av_dict_set_int(&opts, "lowres", stream_lowres, 0);

    av_dict_set(&opts, "flags", "+copy_opaque", AV_DICT_MULTIKEY);

    if (avctx->codec_type == AVMEDIA_TYPE_VIDEO) {
        ret = create_hwaccel(&avctx->hw_device_ctx);
        if (ret < 0)
            goto fail;
    }

    if ((ret = avcodec_open2(avctx, codec, &opts)) < 0) {
        goto fail;
    }
    ret = check_avoptions(opts);
    if (ret < 0)
        goto fail;

    is->eof = 0;
    ic->streams[stream_index]->discard = AVDISCARD_DEFAULT;
    switch (avctx->codec_type) {
        
    case AVMEDIA_TYPE_VIDEO:
        // is->video_stream = stream_index;
        rGlobal.setVideoStream (stream_index);
        //is->video_st = ic->streams[stream_index];
        // rGlobal.setVideoSt(ic->streams[stream_index]);
        if ((ret = cpp_decoder_init(rGlobal.vidDec, avctx, &rGlobal.vidPackQ)) < 0)
            goto fail;
        rGlobal.vidPackQ.start();
        
        queue_attachments_req = 1;
        break;
    case AVMEDIA_TYPE_SUBTITLE:
        break;
    default:
        break;
    }
    goto out;

fail:
    avcodec_free_context(&avctx);
out:
    av_channel_layout_uninit(&ch_layout);
    av_dict_free(&opts);

    return ret;
}
*/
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
        VideoState *is = getVideoState();
        auto& ic = m_ic;
        int& ret = m_ret;
        auto& pkt = m_pkt;
        // auto&  wait_mutex = m_wait_mutex;
/*
        if (is->paused != is->last_paused) {
            is->last_paused = is->paused;
            if (is->paused)
                is->read_pause_return = av_read_pause(ic);
            else
                av_read_play(ic);
        }
        */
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
        /*
        if (is->seek_req) {
            int64_t seek_target = is->seek_pos;
            int64_t seek_min    = is->seek_rel > 0 ? seek_target - is->seek_rel + 2: INT64_MIN;
            int64_t seek_max    = is->seek_rel < 0 ? seek_target - is->seek_rel - 2: INT64_MAX;
// FIXME the +-2 is due to rounding being not done in the correct direction in generation
//      of the seek_pos/seek_rel variables

            ret = avformat_seek_file(is->ic, -1, seek_min, seek_target, seek_max, is->seek_flags);
            if (ret < 0) {
                av_log(NULL, AV_LOG_ERROR,
                       "%s: error while seeking\n", is->ic->url);
            } else {
                if (rGlobal.audioStream() >= 0) {
                    rAudioPackQ.cleanForSeek();
                    // packet_queue_flush(&is->audioq);
                }
                if (rGlobal.subtitleStream() >= 0) {
                    rSubPackQ.cleanForSeek();
                    // packet_queue_flush(&is->subtitleq);
                }
                if (rGlobal.haveVideoStreamream() >= 0) {
                    rVidPackQ.cleanForSeek();
                    // packet_queue_flush(&is->videoq);
                }
                if (is->seek_flags & AVSEEK_FLAG_BYTE) {
                   // set_clock(&is->extclk, NAN, 0);
                   rExtclk.setClock(NAN, 0);
                } else {
                   // set_clock(&is->extclk, seek_target / (double)AV_TIME_BASE, 0);
                    rExtclk.setClock(seek_target / (double)AV_TIME_BASE, 0);
                }
            }
            is->seek_req = 0;
            queue_attachments_req = 1;
            is->eof = 0;
            if (pausedCache())
                step_to_next_frame(is);
        }
        */
        if (queue_attachments_req) {
            if (rGlobal.haveVideoStream() && m_disposition & AV_DISPOSITION_ATTACHED_PIC) {
                if ((ret = av_packet_ref(pkt, m_attached_pic)) < 0) {
                    // sendExitNtfToSub();
                    rGlobal.setAbort(true);
                    break;
                    // goto fail;
                }
                // packet_queue_put(&is->videoq, pkt);
                auto bC = rVidPackQ.procLastUnpushPack();
                if (!bC) {
                    break;
                }
                rVidPackQ.pushPack (pkt);
                /*
                pkt->stream_index = is->video_stream;
                rVidPackQ.pushImportant(pkt);
                */
                // packet_queue_put_nullpacket(&is->videoq, pkt, is->video_stream);
            }
            queue_attachments_req = 0;
        }

        /* if the queue are full, no need to read more */
        if (infinite_buffer<1 &&
              (rAudioPackQ.size() + rVidPackQ.size() + rSubPackQ.size() > MAX_QUEUE_SIZE
            // || (stream_has_enough_packets(is->audio_st, is->audio_stream, &is->audioq) &&
            || (!rAudioPackQ.mabeNeetPush()  &&
                // stream_has_enough_packets(is->video_st, is->video_stream, &is->videoq) &&
                !rVidPackQ.mabeNeetPush ()))) {
            /* wait 10 ms */
            
            // SDL_LockMutex(wait_mutex);
            // SDL_CondWaitTimeout(is->continue_read_thread, wait_mutex, 10);
            // SDL_UnlockMutex(wait_mutex);
            break;
        }
        if (!pausedCache()&&
            // (!is->audio_st || (is->auddec.finished == is->audioq.serial && frame_queue_nb_remaining(&is->sampq) == 0)) &&
            (!rGlobal.haveAudioStream () || (rAudDec.finished == rAudioPackQ.serial() && rSampQ.size() == 0)) &&
            // (!is->video_st || (is->viddec.finished == is->videoq.serial && frame_queue_nb_remaining(&is->pictq) == 0))) {
            (!rGlobal.haveVideoStream() || (rDecoder.finished == rVidPackQ.serial() && rPictQ.size() == 0))) {
            if (loop != 1 && (!loop || --loop)) {
                // stream_seek(is, start_time != AV_NOPTS_VALUE ? start_time : 0, 0, 0);
            } else if (autoexit) {
                ret = AVERROR_EOF;
                // goto fail;
                // sendExitNtfToSub();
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
        ret = av_read_frame(ic, pkt);
        if (ret < 0) {
            if ((ret == AVERROR_EOF || avio_feof(ic->pb))/* && !is->eof*/) {
                /*
                if (is->video_stream >= 0) {
                    pkt->stream_index = is->video_stream;
                    rVidPackQ.pushImportant(pkt);
                    bC = rVidPackQ.procLastUnpushPack();
                    if (!bC) {
                        break;
                    }
                    // packet_queue_put_nullpacket(&is->videoq, pkt, is->video_stream);
                }
                if (is->audio_stream >= 0) {
                    pkt->stream_index = is->audio_stream;
                    rAudioPackQ.pushImportant(pkt);
                    bC = rAudioPackQ.procLastUnpushPack();
                    if (!bC) {
                        break;
                    }
                    // packet_queue_put_nullpacket(&is->audioq, pkt, is->audio_stream);
                }
                if (is->subtitle_stream >= 0) {
                    pkt->stream_index = is->subtitle_stream ;
                    rSubPackQ.pushImportant(pkt);
                    bC = rSubPackQ.procLastUnpushPack();
                    if (!bC) {
                        break;
                    }
                    // packet_queue_put_nullpacket(&is->subtitleq, pkt, is->subtitle_stream);
                }
                */
                // is->eof = 1;
            }
            if (ic->pb && ic->pb->error) {
                /*
                if (autoexit)
                    goto fail;
                else
                    break;
                */
                if (autoexit) {
                    rGlobal.setAbort(true);
                    // sendExitNtfToSub();
                }
                break;
            }
            /*
            SDL_LockMutex(wait_mutex);
            SDL_CondWaitTimeout(is->continue_read_thread, wait_mutex, 10);
            SDL_UnlockMutex(wait_mutex);
            */
            break;
        } else {
            // is->eof = 0;
        }
        /* check if packet is in play range specified by user, then queue, otherwise discard */
        auto stream_start_time = ic->streams[pkt->stream_index]->start_time;
        auto pkt_ts = pkt->pts == AV_NOPTS_VALUE ? pkt->dts : pkt->pts;
        auto pkt_in_play_range = duration == AV_NOPTS_VALUE ||
                (pkt_ts - (stream_start_time != AV_NOPTS_VALUE ? stream_start_time : 0)) *
                av_q2d(ic->streams[pkt->stream_index]->time_base) -
                (double)(start_time != AV_NOPTS_VALUE ? start_time : 0) / 1000000
                <= ((double)duration / 1000000);
        if (pkt->stream_index == rGlobal.audioStream() && pkt_in_play_range) {
            // packet_queue_put(&is->audioq, pkt);
            rAudioPackQ.pushPack (pkt);
        } else if (pkt->stream_index == rGlobal.videoStream() && pkt_in_play_range
                   && !(m_disposition & AV_DISPOSITION_ATTACHED_PIC)) {
            // packet_queue_put(&is->videoq, pkt);
            rVidPackQ.pushPack (pkt);
        } else if (pkt->stream_index == rGlobal.subtitleStream() && pkt_in_play_range) {
            // packet_queue_put(&is->subtitleq, pkt);
            rSubPackQ.pushPack (pkt);
        } else {
            av_packet_unref(pkt);
        }
    // }

    ret = 0;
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
    /*
    auto pT = (decoThUserLogic*) ctx;
    NeetExitNtfAskMsg msg;
    pT->getServer().sendMsg(msg);
    pT->setState(pT->readState_willExit);
    return 1; //is->abort_request;
    */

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
        VideoState *is = getVideoState();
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
/*
        wait_mutex = SDL_CreateMutex();
        if (!wait_mutex) {
            av_log(NULL, AV_LOG_FATAL, "SDL_CreateMutex(): %s\n", SDL_GetError());
            ret = AVERROR(ENOMEM);
            // goto fail;
            nRet = procPacketFunRetType_exitNow;
            break;
        }
*/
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
            // goto fail;
            nRet = procPacketFunRetType_exitNow;
            break;
        }
        if (scan_all_pmts_set)
            av_dict_set(&format_opts, "scan_all_pmts", NULL, AV_DICT_MATCH_CASE);
        remove_avoptions(&format_opts, codec_opts);

        ret = check_avoptions(format_opts);
        if (ret < 0) {
            //goto fail;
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

        // is->max_frame_duration = (ic->iformat->flags & AVFMT_TS_DISCONT) ? 10.0 : 3600.0;
        /*
        decUpdateToMainAskMsg  upMsg;
        auto upPack = upMsg.pack();
        upPack->m_max_frame_duration = (ic->iformat->flags & AVFMT_TS_DISCONT) ? 10.0 : 3600.0;
        getServer().sendMsg(upMsg);
        */
        if (!window_title && (t = av_dict_get(ic->metadata, "title", NULL, 0)))
            window_title = av_asprintf("%s - %s", t->value, input_filename);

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

        if (!video_disable)
            st_index[AVMEDIA_TYPE_VIDEO] =
                av_find_best_stream(ic, AVMEDIA_TYPE_VIDEO,
                        st_index[AVMEDIA_TYPE_VIDEO], -1, NULL, 0);
        if (!audio_disable)
            st_index[AVMEDIA_TYPE_AUDIO] =
                av_find_best_stream(ic, AVMEDIA_TYPE_AUDIO,
                        st_index[AVMEDIA_TYPE_AUDIO],
                        st_index[AVMEDIA_TYPE_VIDEO],
                        NULL, 0);
        if (!video_disable && !subtitle_disable)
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

        /* open the streams */
        /*
        if (st_index[AVMEDIA_TYPE_AUDIO] >= 0) {
            //cpp_stream_component_open_base(st_index[AVMEDIA_TYPE_AUDIO]);
            initAudioAskMsg  msg;
            auto p = msg.pack();
            p->m_streamIndex = st_index[AVMEDIA_TYPE_AUDIO];
            getServer().sendMsg(msg);
        }
        */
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
        /*
        if (st_index[AVMEDIA_TYPE_SUBTITLE] >= 0) {
            cpp_stream_component_open_base(st_index[AVMEDIA_TYPE_SUBTITLE]);
        }
        if (rGlobal.showMode() == VideoState::SHOW_MODE_NONE)
            rGlobal.setShowMode(ret >= 0 ? SHOW_MODE_VIDEO : VideoState::SHOW_MODE_RDFT);
        if (rGlobal.videoStream() < 0 && rGlobal.audioStream() < 0) {
            av_log(NULL, AV_LOG_FATAL, "Failed to open file '%s' or configure filtergraph\n",
                    rGlobal.fileName());
            ret = -1;
            //goto fail;
            nRet = procPacketFunRetType_exitNow;
            break;
        } */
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
        // VideoState *is = getVideoState();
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

