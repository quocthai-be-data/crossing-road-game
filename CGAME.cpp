#include "CGAME.h"
#include <limits>
#include <utility>
using namespace std;

CGAME::CGAME()
    : mLightCar(SCREEN_WIDTH - 3, LANE_CAR_Y - 1),
      mLightTruck(SCREEN_WIDTH - 3, LANE_TRUCK_Y - 1),
      mLevel(1), mFrameCount(0),
      mLevelScore(MAX_SCORE_PER_LEVEL), mTotalScore(0),
      mLivesRemaining(MAX_ATTEMPTS_PER_LEVEL), mDeathCount(0),
      mState(GameplayState::Playing), mPlayCount(0), mSound(nullptr) {}

int CGAME::vehicleCount() const { return BASE_VEHICLE + mLevel - 1; }

void CGAME::initObjects() {
    int count = vehicleCount();
    int spacing = SCREEN_WIDTH / (count + 1);
    mCars.clear(); mTrucks.clear(); mBirds.clear(); mDinos.clear();
    for (int i = 0; i < count; i++) {
        int offset = (i % 2 == 0) ? 0 : spacing / 2;  // Stagger positions to reduce overlap
        mCars.emplace_back((i * spacing + offset) % SCREEN_WIDTH, LANE_CAR_Y, 1);
        mTrucks.emplace_back((i * spacing + spacing / 3) % SCREEN_WIDTH, LANE_TRUCK_Y, -1);
        mBirds.emplace_back((i * spacing + offset) % SCREEN_WIDTH, LANE_BIRD_Y, 1);
        mDinos.emplace_back((i * spacing + spacing / 3) % SCREEN_WIDTH, LANE_DINO_Y, -1);
    }
}

void CGAME::drawLayout() {
    DrawScreenBorder();
    // Finish line — one write per row
    SetColor(10);
    WriteHLine(0, FINISH_Y, SCREEN_WIDTH, '=');
    // Lane borders (skip if out of range after scale)
    SetColor(8);
    int lanes[] = { LANE_BIRD_Y-1, LANE_BIRD_Y+1, LANE_DINO_Y-1, LANE_DINO_Y+1,
                    LANE_CAR_Y-1, LANE_CAR_Y+1, LANE_TRUCK_Y-1, LANE_TRUCK_Y+1 };
    for (int lane : lanes) {
        if (lane > 0 && lane < SCREEN_HEIGHT)
            WriteHLine(0, lane, SCREEN_WIDTH, '-');
    }
    ResetColor();
    drawHudStats();
}

void CGAME::startGame() {
    mLevel = 1;
    mTotalScore = 0;
    startNewLevel();
}

void CGAME::startNewLevel() {
    FastClear();
    mLevelScore = MAX_SCORE_PER_LEVEL;
    mLivesRemaining = MAX_ATTEMPTS_PER_LEVEL;
    mDeathCount = 0;
    mState = GameplayState::Playing;
    initObjects();
    mLightCar.setPos(SCREEN_WIDTH - 3, LANE_CAR_Y - 1);
    mLightTruck.setPos(SCREEN_WIDTH - 3, LANE_TRUCK_Y - 1);
    drawLayout();
    mPlayer.reset();
    mPlayer.draw();
    mFrameCount = 0;
}

void CGAME::resetLevel() {
    // Retry same level while retaining the current penalty and remaining lives.
    FastClear();
    initObjects();
    mLightCar.setPos(SCREEN_WIDTH - 3, LANE_CAR_Y - 1);
    mLightTruck.setPos(SCREEN_WIDTH - 3, LANE_TRUCK_Y - 1);
    drawLayout();
    mPlayer.reset();
    mPlayer.draw();
    mFrameCount = 0;
    mState = GameplayState::Playing;
}

void CGAME::resetFullGame() { startGame(); }

void CGAME::updatePosVehicle() {
    // Build pointer lanes for traffic light control
    vector<CVEHICLE*> carLane, truckLane;
    for (auto& c : mCars)   carLane.push_back(&c);
    for (auto& t : mTrucks) truckLane.push_back(&t);

    // Traffic lights only affect vehicles, NOT animals
    if (mLightCar.update())   mLightCar.applyToLane(carLane);
    if (mLightTruck.update()) mLightTruck.applyToLane(truckLane);
    mLightCar.draw(); 
    mLightTruck.draw();

    // Draw-first pattern: draw at new pos, then restore old pos (no blank frame)
    for (auto& c : mCars) {
        int oldX = c.getX();
        c.update();
        if (oldX != c.getX()) { c.draw(); RestoreCell(oldX, c.getY()); }
    }
    for (auto& t : mTrucks) {
        int oldX = t.getX();
        t.update();
        if (oldX != t.getX()) { t.draw(); RestoreCell(oldX, t.getY()); }
    }
}

void CGAME::updatePosAnimal() {
    // Animals move CONTINUOUSLY - no traffic light control
    mFrameCount++;
    // Draw-first pattern: draw at new pos, then restore old pos (no blank frame)
    bool sfxOn = mSound && mSound->isSFXEnabled();
    for (auto& b : mBirds) {
        int oldX = b.getX();
        b.update();
        if (oldX != b.getX()) { b.draw(); RestoreCell(oldX, b.getY()); }
        if (sfxOn && mFrameCount % 30 == 0) b.tell();
    }
    for (auto& d : mDinos) {
        int oldX = d.getX();
        d.update();
        if (oldX != d.getX()) { d.draw(); RestoreCell(oldX, d.getY()); }
        if (sfxOn && mFrameCount % 40 == 0) d.tell();
    }
}

void CGAME::updatePosPeople(char dir) {
    if (mState != GameplayState::Playing || dir == ' ') return;
    mPlayer.moveDir(dir);
    resolvePlayerState();
}

void CGAME::resolvePlayerState() {
    if (checkCollision()) {
        handleCollision();
    }
    else if (playerFinish()) {
        handleFinish();
    }
}

bool CGAME::checkCollision() {
    for (auto& c : mCars)   if (mPlayer.isImpact(&c)) return true;
    for (auto& t : mTrucks) if (mPlayer.isImpact(&t)) return true;
    for (auto& b : mBirds)  if (mPlayer.isImpact(&b)) return true;
    for (auto& d : mDinos)  if (mPlayer.isImpact(&d)) return true;
    return false;
}

void CGAME::handleCollision() {
    if (mState != GameplayState::Playing || mPlayer.isDead()) return;
    mPlayer.setDead();
    mDeathCount++;
    mLivesRemaining = (std::max)(0, mLivesRemaining - 1);
    mLevelScore = (std::max)(0, mLevelScore - 1);
    if (mSound) mSound->playCollision();

    if (isEndGame()) {
        mState = GameplayState::GameOver;
        GotoXY(CenterX(36), SCREEN_HEIGHT / 2);
        SetColor(12); cout << "GAME OVER! No attempts remaining."; ResetColor();
    } else {
        mState = GameplayState::AwaitingRetry;
        GotoXY(CenterX(46), SCREEN_HEIGHT / 2);
        SetColor(12); cout << "YOU DIED! Deaths: " << mDeathCount << " | Lives left: " << mLivesRemaining; ResetColor();
        GotoXY(CenterX(50), SCREEN_HEIGHT / 2 + 1);
        SetColor(7); cout << "[Y] Retry this level   [N]/ESC: Return to Menu"; ResetColor();
    }
}

void CGAME::handleFinish() {
    if (mState != GameplayState::Playing) return;
    // Only a completed level contributes points to the total score.
    mTotalScore += mLevelScore;
    mLevel++;
    if (mSound) mSound->playWin();
    if (!isWinGame()) {
        startNewLevel();
    } else {
        mState = GameplayState::Won;
    }
    // If win game, main.cpp handles the win screen
}

namespace {
constexpr const char* SAVE_MAGIC = "CROSSING_ROAD_SAVE";

bool isValidPlayerNameInSave(const string& name) {
    if (name.empty() || name.size() > 20 || name.find('|') != string::npos) return false;
    return all_of(name.begin(), name.end(), [](unsigned char ch) {
        return ch >= 32 && ch <= 126;
    });
}

bool isValidVehicle(const CVEHICLE& item, int savedWidth, int savedHeight,
                    int expectedSpeed, int expectedDirection, char expectedSymbol) {
    return item.getX() >= 0 && item.getX() < savedWidth &&
           item.getY() >= 0 && item.getY() < savedHeight && item.getSpeed() == expectedSpeed &&
           item.getDirection() == expectedDirection && item.getSymbol() == expectedSymbol;
}

bool isValidAnimal(const CANIMAL& item, int savedWidth, int savedHeight,
                   int expectedSpeed, int expectedDirection, char expectedSymbol) {
    return item.getX() >= 0 && item.getX() < savedWidth &&
           item.getY() >= 0 && item.getY() < savedHeight && item.getSpeed() == expectedSpeed &&
           item.getDirection() == expectedDirection && item.getSymbol() == expectedSymbol;
}
}

// V2 is versioned and written through a temporary file.  V1 is read only as a
// migration path so existing players can keep their saves.
bool CGAME::saveGame(const string& path) {
    const string temporaryPath = path + ".tmp";
    ofstream f(temporaryPath, ios::trunc);
    if (!f) return false;

    f << SAVE_MAGIC << ' ' << SAVE_FORMAT_VERSION << '\n';
    f << mLevel << ' ' << vehicleCount() << ' ' << SCREEN_WIDTH << ' ' << SCREEN_HEIGHT << '\n';
    f << mLevelScore << ' ' << mTotalScore << ' ' << mLivesRemaining << ' '
      << mDeathCount << '\n';
    f << mPlayCount << '\n';
    f << mPlayerName << '\n';
    for (auto& c : mCars)   c.save(f);
    for (auto& t : mTrucks) t.save(f);
    for (auto& b : mBirds)  b.save(f);
    for (auto& d : mDinos)  d.save(f);
    mPlayer.save(f);
    mLightCar.save(f);
    mLightTruck.save(f);
    f.flush();
    const bool writeSucceeded = f.good();
    f.close();
    if (!writeSucceeded) {
        DeleteFileA(temporaryPath.c_str());
        return false;
    }

    if (!MoveFileExA(temporaryPath.c_str(), path.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileA(temporaryPath.c_str());
        return false;
    }
    return true;
}

bool CGAME::loadGame(const string& path) {
    ifstream f(path);
    if (!f) return false;
    string header;
    getline(f, header);

    bool isLegacyFormat = false;
    int version = 0;
    int savedWidth = SCREEN_WIDTH, savedHeight = SCREEN_HEIGHT;
    if (header.rfind(SAVE_MAGIC, 0) == 0) {
        istringstream headerStream(header);
        string magic;
        if (!(headerStream >> magic >> version) || magic != SAVE_MAGIC ||
            version != SAVE_FORMAT_VERSION) return false;
    } else {
        isLegacyFormat = true;
        // The old format did not store playfield dimensions.  Use a generous
        // temporary range while parsing, then infer dimensions from entities.
        savedWidth = 10000;
        savedHeight = 10000;
        f.clear();
        f.seekg(0);
    }

    int level = 0, count = 0, levelScore = 0, totalScore = 0;
    int livesRemaining = 0, deathCount = 0, playCount = 0;
    string playerName;

    if (!(f >> level >> count)) return false;
    if (isLegacyFormat) {
        if (!(f >> levelScore >> totalScore >> deathCount)) return false;
        livesRemaining = levelScore;
        f.ignore((numeric_limits<streamsize>::max)(), '\n');
        if (!getline(f, playerName) || !(f >> playCount)) return false;
    } else {
        if (!(f >> savedWidth >> savedHeight)) return false;
        if (!(f >> levelScore >> totalScore >> livesRemaining >> deathCount)) return false;
        if (!(f >> playCount)) return false;
        f.ignore((numeric_limits<streamsize>::max)(), '\n');
        if (!getline(f, playerName)) return false;
    }

    const int expectedCount = BASE_VEHICLE + level - 1;
    if (level < 1 || level > MAX_LEVEL || count != expectedCount ||
        savedWidth < MIN_SCREEN_WIDTH || savedWidth > 10000 ||
        savedHeight < MIN_SCREEN_HEIGHT || savedHeight > 10000 ||
        levelScore < 0 || levelScore > MAX_SCORE_PER_LEVEL ||
        totalScore < 0 || totalScore > MAX_LEVEL * MAX_SCORE_PER_LEVEL ||
        livesRemaining < 1 || livesRemaining > MAX_ATTEMPTS_PER_LEVEL ||
        deathCount < 0 || deathCount >= MAX_ATTEMPTS_PER_LEVEL ||
        playCount < 1 || !isValidPlayerNameInSave(playerName)) return false;

    vector<CCAR> cars(count);
    vector<CTRUCK> trucks(count);
    vector<CBIRD> birds(count);
    vector<CDINAUSOR> dinos(count);
    for (auto& c : cars) {
        c.load(f);
        if (!f || !isValidVehicle(c, savedWidth, savedHeight, 2, 1, 'C')) return false;
    }
    for (auto& t : trucks) {
        t.load(f);
        if (!f || !isValidVehicle(t, savedWidth, savedHeight, 1, -1, 'T')) return false;
    }
    for (auto& b : birds) {
        b.load(f);
        if (!f || !isValidAnimal(b, savedWidth, savedHeight, 2, 1, 'B')) return false;
    }
    for (auto& d : dinos) {
        d.load(f);
        if (!f || !isValidAnimal(d, savedWidth, savedHeight, 1, -1, 'D')) return false;
    }

    CPEOPLE player;
    CTRAFFICLIGHT lightCar(SCREEN_WIDTH - 3, LANE_CAR_Y - 1);
    CTRAFFICLIGHT lightTruck(SCREEN_WIDTH - 3, LANE_TRUCK_Y - 1);
    player.load(f);
    lightCar.load(f);
    lightTruck.load(f);
    if (!f || player.isDead() || player.getX() < 0 || player.getX() >= savedWidth ||
        player.getY() < 0 || player.getY() >= savedHeight ||
        !lightCar.isValid() || !lightTruck.isValid()) return false;

    if (isLegacyFormat) {
        int maxX = player.getX();
        int maxY = player.getY();
        auto includePosition = [&](int x, int y) {
            maxX = (std::max)(maxX, x);
            maxY = (std::max)(maxY, y);
        };
        for (const auto& c : cars) includePosition(c.getX(), c.getY());
        for (const auto& t : trucks) includePosition(t.getX(), t.getY());
        for (const auto& b : birds) includePosition(b.getX(), b.getY());
        for (const auto& d : dinos) includePosition(d.getX(), d.getY());
        savedWidth = (std::max)(80, maxX + 5);
        savedHeight = (std::max)(30, maxY + 5);
    }

    auto scaleX = [&](int x) {
        return static_cast<int>(static_cast<long long>(x) * (SCREEN_WIDTH - 1) /
                                (savedWidth - 1));
    };
    auto scaleY = [&](int y) {
        return static_cast<int>(static_cast<long long>(y) * (SCREEN_HEIGHT - 1) /
                                (savedHeight - 1));
    };
    for (auto& c : cars) c.setPos(scaleX(c.getX()), LANE_CAR_Y);
    for (auto& t : trucks) t.setPos(scaleX(t.getX()), LANE_TRUCK_Y);
    for (auto& b : birds) b.setPos(scaleX(b.getX()), LANE_BIRD_Y);
    for (auto& d : dinos) d.setPos(scaleX(d.getX()), LANE_DINO_Y);
    player.setPos((std::min)(SCREEN_WIDTH - 2, scaleX(player.getX())),
                  (std::max)(FINISH_Y + 1, (std::min)(SCREEN_HEIGHT - 2, scaleY(player.getY()))));

    // Commit only after every field passed validation.  A bad file leaves the
    // active game completely unchanged.
    mLevel = level;
    mLevelScore = levelScore;
    mTotalScore = totalScore;
    mLivesRemaining = livesRemaining;
    mDeathCount = deathCount;
    mPlayCount = playCount;
    mPlayerName = playerName;
    mCars = move(cars);
    mTrucks = move(trucks);
    mBirds = move(birds);
    mDinos = move(dinos);
    mPlayer = player;
    mLightCar = lightCar;
    mLightTruck = lightTruck;
    mState = GameplayState::Playing;
    mFrameCount = 0;

    // Apply traffic-light states to vehicles after a successful load.
    vector<CVEHICLE*> carLane, truckLane;
    for (auto& c : mCars)   carLane.push_back(&c);
    for (auto& t : mTrucks) truckLane.push_back(&t);
    mLightCar.applyToLane(carLane);
    mLightTruck.applyToLane(truckLane);

    redrawAll();
    return true;
}

bool CGAME::playerDead()   const { return mPlayer.isDead(); }
bool CGAME::playerFinish() const { return mPlayer.isFinish(); }
int  CGAME::getLevel()     const { return mLevel; }

int  CGAME::getLevelScore()       const { return mLevelScore; }
int  CGAME::getTotalScore()       const { return mTotalScore; }
int  CGAME::getLivesRemaining()   const { return mLivesRemaining; }
bool CGAME::isEndGame()           const { return mLivesRemaining <= 0; }
bool CGAME::isWinGame()           const { return mLevel > MAX_LEVEL; }
GameplayState CGAME::getState()   const { return mState; }
bool CGAME::canUpdateWorld()      const { return mState == GameplayState::Playing; }
bool CGAME::isPaused()            const { return mState == GameplayState::Paused; }
void CGAME::pause() {
    if (mState == GameplayState::Playing) mState = GameplayState::Paused;
}
void CGAME::resume() {
    if (mState == GameplayState::Paused) mState = GameplayState::Playing;
}

void CGAME::drawHudStats() {
    GotoXY(2, 0);
    SetColor(11); cout << "LEVEL: " << setw(2) << mLevel << "  "; ResetColor();
    SetColor(12); cout << "LIVES: " << setw(2) << mLivesRemaining << "  "; ResetColor();
    SetColor(14); cout << "LEVEL SCORE: " << setw(2) << mLevelScore << "*  "; ResetColor();
    SetColor(13); cout << "TOTAL: " << setw(3) << mTotalScore << "    "; ResetColor();
    SetColor(7); cout << "Move: W A S D   Pause: P"; ResetColor();
}

void CGAME::drawScoreBoard() {
    drawHudStats();
}

void CGAME::setPlayerInfo(const string& name, int playCount) {
    mPlayerName = name; mPlayCount = playCount;
}
string CGAME::getPlayerName() const { return mPlayerName; }
int    CGAME::getPlayCount()  const { return mPlayCount; }

Record CGAME::buildRecord() const {
    Record rec;
    rec.playCount = mPlayCount;
    rec.playerName = mPlayerName;
    rec.highestLevel = isWinGame() ? MAX_LEVEL : mLevel;
    rec.totalScore = mTotalScore;
    return rec;
}

void CGAME::setSoundManager(CSoundManager* sm) { mSound = sm; }
void CGAME::setLevel(int level) { mLevel = level; }
void CGAME::setTotalScore(int score) { mTotalScore = score; }

void CGAME::redrawAll() {
    FastClear();
    drawLayout();
    for (auto& c : mCars)   c.draw();
    for (auto& t : mTrucks) t.draw();
    for (auto& b : mBirds)  b.draw();
    for (auto& d : mDinos)  d.draw();
    mPlayer.draw();
    mLightCar.draw();
    mLightTruck.draw();
}

static int wrapX(int x, int w) {
    if (w <= 0) return 0;
    int r = x % w;
    if (r < 0) r += w;
    return r;
}

// After console resize — snap entities to new width/lanes without resetting level
void CGAME::onPlayfieldResized() {
    for (auto& c : mCars)   c.setPos(wrapX(c.getX(), SCREEN_WIDTH), LANE_CAR_Y);
    for (auto& t : mTrucks) t.setPos(wrapX(t.getX(), SCREEN_WIDTH), LANE_TRUCK_Y);
    for (auto& b : mBirds)  b.setPos(wrapX(b.getX(), SCREEN_WIDTH), LANE_BIRD_Y);
    for (auto& d : mDinos)  d.setPos(wrapX(d.getX(), SCREEN_WIDTH), LANE_DINO_Y);

    mLightCar.setPos(SCREEN_WIDTH - 3, LANE_CAR_Y - 1);
    mLightTruck.setPos(SCREEN_WIDTH - 3, LANE_TRUCK_Y - 1);

    int px = mPlayer.getX();
    int py = mPlayer.getY();
    // Map player Y proportionally if height changed
    if (g_PrevPlayHeight > 1 && g_PrevPlayHeight != SCREEN_HEIGHT) {
        py = (int)((long long)py * (SCREEN_HEIGHT - 1) / (g_PrevPlayHeight - 1));
    }
    if (px > SCREEN_WIDTH - 2) px = SCREEN_WIDTH - 2;
    if (px < 0) px = 0;
    if (py < FINISH_Y) py = FINISH_Y;
    if (py > SCREEN_HEIGHT - 2) py = SCREEN_HEIGHT - 2;
    mPlayer.setPos(px, py);
}
