# Lil Slam2 Lite — private 3.8.0 release candidate

Lil Slam2 Lite uses the 4x oversampled audio engine selected by Matt in a blind
comparison and approved after his real guitar test. The DSP, routing, parameter
specifications, and original static artwork are byte-for-byte identical to the
qualified private Lil Slam2 Lite 4x Test source; only the final product identity,
isolated preset storage, installer metadata and Windows CI validation/staging
workflow were adapted. No IR loader or compressor. Stock cab and output peak
protection, 96 engine samples of processing latency, centered defaults and mono/
stereo routing are retained. No WebView, tuner, telemetry or animated intro.

Product name Lil Slam2 Lite; plugin code Ls4F / manufacturer SlSt; bundle ID
com.slimestudios.lilslam2.lite.release4x, with independent 4x release preset
bank, host state tag and installer ID. The regular v3.8.0 release, prior 8x
source backup and private 4x Test installation are not modified. The Windows
installer refuses to overwrite an unknown same-name prior Lite plugin.

## Evidence and limits

The previous private test report is in Results/4x_PRIVATE_QUALIFICATION.md.
Original 8x and selected 4x are not bit-identical. The 4x candidate was exact to
the selected audition; actual Mac testing recorded 45% less process CPU during
playing with the editor closed and 67% less at closed idle. Open-window CPU
reduction has not been established (WebKit helper processes were excluded).
Mac synthetic wall-clock timing tests showed a rare outlier even after a
clean 20-second run; physical guitar recording analysis showed no clipping or
obvious digital dropouts, and Matt approved the tone. These are historical Mac
results of the same engine, not Windows results. No blanket compatibility or
hardware claims are made.

## Native builds

Windows CI runs strictly on an isolated private Windows build branch. The
official 3.8.0 Windows manual VST3 package is hash-verified and extracted, not
installed. Required tests: official 22 cases, Lite 13 cases, actual native 4x
strict null, 8x tonal characterization, state and native control tests,
pluginval strictness 10 (GUI-specific pluginval tests skipped on CI; separate
native controls and editor exercises retained). The complete native CPU matrix
and 60-second playing run are recorded. The original zero-overrun/50% p99
timing criteria are reported honestly; a hosted runner wall-clock outlier is
an unresolved timing flag, not a pass. CI stages private candidates only after
required audio and functional tests pass; no release publication or claim of
physical Windows DAW testing. See QualificationStatus.json and logs.

To build Mac later, run the local Tools/BuildLite.py on the Mac; no remote
Mac build is configured in this branch. Read INSTALL.txt after platform
qualification, and keep all source and notices when redistributing under AGPLv3.
