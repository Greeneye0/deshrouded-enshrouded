// One reading of the input per frame, and a key for every piece. Included inside menu.h's namespace, before the drawing.
//
// The game builds its UI four times for every frame it shows: three passes that only lay out and take input, then the one
// that draws (re/atlas/ui-framework.md). A pass draws a piece where the pass before laid out the piece of the same key;
// pieces without a key are numbered as they come. So a highlight that came or went between two passes of a frame moved every
// piece after it into its neighbour's place for that frame. Hence: mouse, keys, controller and settings are read in a frame's
// first pass and stay for the others, and every piece has a key made of what it is and where.
bool firstPass = true;     // this pass is its frame's first one
bool passBeforeDrew = true;
ULONGLONG drewAt = 0;

#ifdef DESHROUDED_DEV
// dev: "input every pass, pieces numbered, sweep the cursor, own drawing" in the file ui-test (1 1 1 0: as it was up to 1.3.2)
bool testEveryPass = false, testNumbered = false, testSweep = false, testOwnDrawing = false;
bool passDraws = false;
unsigned testPasses = 0, testFrames = 0, testPieces = 0, testWrong = 0, testWrongFrames = 0, testWrongNow = 0;
float testOriginX = 0, testOriginY = 0;
#endif

// Whether this pass is the one whose drawing reaches the screen. Without the layout every pass counts as a frame.
bool PassDraws() {
    uint8_t* context = nullptr;
    uint32_t mode = 0;
    return !R.frames || !root || !*root || !Peek(*root, R.uiContext, context) || !context || !Peek(context, R.uiPass, mode) ||
           mode == R.uiDrawPass;
}

// A UI pass begins; true in its frame's first one.
bool NextPass() {
    const bool draws = PassDraws();
    const ULONGLONG now = GetTickCount64();
    // (no drawing pass for this long: the passes are not what they were, or the UI rested)
    firstPass = passBeforeDrew || now - drewAt > 250;
    passBeforeDrew = draws;
    if (draws) drewAt = now;
#ifdef DESHROUDED_DEV
    ++testPasses;
    if (firstPass) {
        ++testFrames;
        if (testWrongNow) ++testWrongFrames;
        testWrongNow = 0;
    }
    passDraws = draws;
    if (testEveryPass) firstPass = true;
#endif
    return firstPass;
}

enum Piece : uint32_t { kRect = 1, kText, kSlice, kPicture, kWidget, kFrame, kStone, kStoneLit, kCursor };

struct UsedKey {
    uint64_t key;
    uint32_t page;
} usedKeys[512];
uint32_t keyPage = 1;
void NewPage() { ++keyPage; } // the panel's pieces begin: a key is used once in it

uint64_t Key(Piece piece, float x, float y, float w, float h) {
#ifdef DESHROUDED_DEV
    if (testNumbered) return 0;
#endif
    constexpr uint64_t kPrime = 0x100000001b3ull;
    uint64_t key = (0xcbf29ce484222325ull ^ piece) * kPrime;
    for (float v : {x, y, w, h}) key = (key ^ uint32_t(lroundf(v * 8))) * kPrime;
    for (int again = 0; again < 64; ++again) { // two alike in one place: each its own
        key &= 0x7fffffffffffffffull;
        if (!key) key = 1; // (0: numbered by the game)
        size_t at = size_t((key ^ key >> 29) & 511);
        for (int i = 0; i < 512 && usedKeys[at].page == keyPage && usedKeys[at].key != key; ++i) at = (at + 1) & 511;
        if (usedKeys[at].page != keyPage) {
            usedKeys[at] = {key, keyPage};
            return key;
        }
        key = (key ^ 0x9e3779b97f4a7c15ull) * kPrime;
    }
    return key;
}

#ifdef DESHROUDED_DEV
// In the drawing pass: is the piece where it belongs?
void CheckPlace(const float* rect, float x, float y, float w, float h) {
    if (!passDraws) return;
    ++testPieces;
    const float want[4] = {x + testOriginX, y + testOriginY, w, h};
    for (int i = 0; i < 4; ++i)
        if (!(fabsf(rect[i] - want[i]) < 1.5f)) {
            ++testWrong, ++testWrongNow;
            return;
        }
}
#endif
