#include "../check.hpp"
#include "clips.hpp"

int main() {
    long ms = 0;
    check(readTime("00:01:02,500", ms) && ms == 62500 && showTime(ms) == "00:01:02,500", "times read and print the same");
    check(readTime(" 01:00:00.000 ", ms) && ms == 3600000, "a full stop is accepted");
    check(!readTime("00:75:00,000", ms) && !readTime("1:2:3,4", ms) && !readTime("soon", ms), "bad times are refused");

    std::istringstream srt("1\r\n00:00:00,000 --> 00:00:08,000\r\nHello\r\nthere\r\n\r\n"
                           "2\n00:00:08,000 --> 00:00:20,000\nSecond\n\n"
                           "3\n00:00:20,500 --> 00:00:40,000 X1:0\nThird\n");
    std::vector<Caption> captions = readSrt(srt);
    check(captions.size() == 3 && captions[0].text == "Hello there" && captions[2].end == 40000, "reads captions from Windows and Mac files");
    std::istringstream empty("just text");
    checkThrows<std::runtime_error>([&] { readSrt(empty); }, "a file without captions is refused");
    std::istringstream backwards("1\n00:00:09,000 --> 00:00:08,000\nHi\n");
    checkThrows<std::runtime_error>([&] { readSrt(backwards); }, "a caption that ends before it starts is refused");

    std::string prompt = makePrompt(captions, 2, 15, 45);
    check(prompt.find("up to 2 moments") != std::string::npos && prompt.find("00:00:20,500 --> 00:00:40,000  Third") != std::string::npos,
          "the prompt has the rules and the transcript");

    std::istringstream reply("Sure! Here are the clips:\n"
                             "CLIP | 00:00:00,000 | 00:00:20,000 | Good | Clear\n"
                             "CLIP | 00:00:08,000 | 00:00:40,000 | Overlap | x\n"
                             "CLIP | 00:00:20,500 | 00:00:40,000 | Also good | x\n"
                             "CLIP | 00:00:20,500 | 00:01:00,000 | Made up end | x\n"
                             "CLIP | 00:00:00,000 | 00:00:08,000 | Short | x\n"
                             "CLIP | 00:00:20,500 | later | Bad time | x\n"
                             "CLIP | 00:00:20,500 | 00:00:40,000\n");
    Review review = reviewReply(reply, captions, 15, 45);
    check(review.accepted.size() == 2 && review.accepted[1].title == "Also good", "good clips are accepted");
    check(review.rejected.size() == 5, "overlap, made-up time, short, unreadable and incomplete clips are rejected");

    FrameRate film = readFrameRate("23.976"), video = readFrameRate("29.97");
    check(toFrames(1001000, film) == 24000 && toFrames(1001000, video) == 30000, "23.976 and 29.97 count real frames");
    check(timecode(30 * 61 + 5, video) == "00:01:01:05", "timecode");
    checkThrows<std::invalid_argument>([] { readFrameRate("31"); }, "an unknown frame rate is refused");

    std::string edl = makeEdl(review.accepted, "talk.mp4", readFrameRate("30"));
    check(edl.find("001  AX       V     C        00:00:00:00 00:00:20:00 01:00:00:00 01:00:20:00") != std::string::npos &&
              edl.find("002  AX       V     C        00:00:20:15 00:00:40:00 01:00:20:00 01:00:39:15") != std::string::npos,
          "the edit list places clips back to back");
    return report();
}
