#pragma once
#include "CPEOPLE.h"
#include "CVEHICLE.h"
#include "CANIMAL.h"
#include "CTRAFFICLIGHT.h"
#include "CSoundManager.h"
#include "CRecordManager.h"
#include <vector>
#include <fstream>
#include <string>

enum class GameplayState {
    Playing,
    Paused,
    AwaitingRetry,
    GameOver,
    Won
};

class CGAME {
    std::vector<CCAR>      mCars;
    std::vector<CTRUCK>    mTrucks;
    std::vector<CBIRD>     mBirds;
    std::vector<CDINAUSOR> mDinos;
    CPEOPLE                mPlayer;

    CTRAFFICLIGHT mLightCar;
    CTRAFFICLIGHT mLightTruck;

    int mLevel;
    int mFrameCount;

    int mLevelScore;
    int mTotalScore;
    int mLivesRemaining;
    int mDeathCount;

    GameplayState mState;

    std::string mPlayerName;
    int         mPlayCount;

    CSoundManager* mSound;

    int vehicleCount() const;
    void resolvePlayerState();
    void drawHudStats();

public:
    CGAME();

    void initObjects();
    void drawLayout();
    void startGame();
    void startNewLevel();
    void resetLevel();
    void resetFullGame();

    void updatePosVehicle();
    void updatePosAnimal();
    void updatePosPeople(char dir);

    bool checkCollision();
    void handleCollision();
    void handleFinish();

    bool saveGame(const std::string& path);
    bool loadGame(const std::string& path);

    bool playerDead()   const;
    bool playerFinish() const;
    int  getLevel()     const;

    int  getLevelScore()       const;
    int  getTotalScore()       const;
    int  getLivesRemaining()   const;
    bool isEndGame()           const;
    bool isWinGame()           const;
    GameplayState getState()   const;
    bool canUpdateWorld()      const;
    bool isPaused()            const;
    void pause();
    void resume();
    void drawScoreBoard();

    void        setPlayerInfo(const std::string& name, int playCount);
    std::string getPlayerName() const;
    int         getPlayCount()  const;

    Record buildRecord() const;

    void setSoundManager(CSoundManager* sm);

    void setLevel(int level);
    void setTotalScore(int score);

    void redrawAll();
    void onPlayfieldResized();
};
