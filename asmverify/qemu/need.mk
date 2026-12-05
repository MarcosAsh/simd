no_ffmpeg = all asmverify check-normalize check-normalize-control check-guards check-qpel-lanes check-lanes check-chroma-lanes
ifneq ($(filter-out $(no_ffmpeg),$(MAKECMDGOALS)),)
ifeq ($(FFMPEG_BUILD),)
$(error set FFMPEG_BUILD to an AArch64 FFmpeg build tree, and FFMPEG_SRC if its sources are not in $$(FFMPEG_BUILD)/src)
endif
endif
