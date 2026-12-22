# AI clip finder

Finding short clips in a long interview takes time. AI can suggest moments quickly, but it can also invent timestamps. This program writes the prompt, then checks every suggestion against the real transcript before making an edit list.

```bash
make
./clipfinder prompt example/interview.srt --count 3 > prompt.txt
# Paste prompt.txt into any AI chat. Save its answer as reply.txt.
./clipfinder check example/interview.srt example/reply.txt --video bakery.mp4 --fps 29.97 --out clips.edl
```

The example interview and reply are made up. The last clip in the reply has a time that does not exist, and the program rejects it.

## How it works

- Reads an `.srt` caption file.
- Rejects clips that overlap, run too long or short, or do not start and end on a real caption.
- Writes a CMX 3600 edit decision list, a format DaVinci Resolve and Premiere Pro can import.
- Handles 23.976, 29.97 and 59.94 frame rates, which do not run at whole numbers.

## Limits

- You paste the prompt yourself. The program does not connect to an AI service, so it needs no account or key.
- The edit list has picture cuts only, not audio.
- Source timecode must start at 00:00:00:00, and drop-frame timecode is not supported.
- It cannot judge if a clip is good. An editor still has to watch it.
