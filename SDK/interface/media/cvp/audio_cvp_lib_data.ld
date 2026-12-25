        audio_cvp_data_begin = .;
	    . = ALIGN(4);
        *(.jlsp_aec_data)
        *(.jlsp_nlp_data)
        *(.jlsp_dns_data)
        *(.jlsp_enc_data)
        *(.jlsp_prep_data)
        *(.jlsp_wn_data)
        *(.jlsp_tri_data)
        *(.jlsp_algv5_data)
        *(.jlsp_agc_data)
        *(.jlsp_dms_hybrid_data)
        *(.jlsp_dms_awn_data)
        *(.sms_data)
        *(.smsvf_data)
        *(.sms_stereo_data)
        *(.dms_data)
        *(.data._*)
        *(.aec_data)
        *(.res_data)
        *(.ns_data)		
        *(.jlsp_data)
        *(.nlp_data)
        *(.der_data)
        *(.qmf_data)
        *(.fft_data)
        audio_cvp_data_end = .;
        audio_cvp_data_size = audio_cvp_data_end - audio_cvp_data_begin ;
	    . = ALIGN(4);
