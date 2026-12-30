# mp32wav.py  -  usage: python mp32wav.py input.mp3 output.wav
import sys
import ffmpeg

src, dst = sys.argv[1], sys.argv[2]

try:
    (
        ffmpeg
        .input(src)
        .output(
            dst,
            map_metadata=-1,
            **{
                'fflags': '+bitexact',
                'ac': 2,
                'ar': 44100,
                'c:a': 'pcm_s16le'
            }
        )
        .run(overwrite_output=True, capture_stdout=True, capture_stderr=True)
    )

    print("Conversion successful!")

except ffmpeg.Error as e:
    print("FFmpeg error:")
    print(e.stderr.decode('utf-8', errors='replace'))