#define _CRT_SECURE_NO_WARNINGS
// 窗口尺寸
#define WIN_WIDTH 800
#define WIN_HEIGHT 600

// 物理常量
#define GRAVITY 1000.0           // 模拟重力加速度 (像素/秒^2)
#define MAX_JUMP_TIME 2    // 最大蓄力时间 (秒)
#define JUMP_VELOCITY_SCALE 350.0 // 初速度缩放系数
#define MAX_BLOCKS 30            // 最大方块数量

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include <graphics.h>

#include <mmsystem.h>       // 引入多媒体系统头文件
#pragma comment(lib, "winmm.lib") // 告诉编译器链接多媒体库
IMAGE imgBackground;



// 游戏状态枚举
typedef enum {
    STATE_READY,  //准备状态 0
    STATE_CHARGING,//蓄力状态 1
    STATE_JUMPING, //起跳 2
    STATE_GAMEOVER//游戏结束 3
} GameState;

// 方块结构体
typedef struct {
    int x, y;           // 世界坐标
    int width, height;  // 尺寸
    COLORREF color; //颜色
} Block;

// 角色结构体
typedef struct {
    double x, y;        // 世界坐标
    int size;           // 小人边长
    double vx, vy;      // 速度
    int isJumping;      // C语言中用int表示bool
    Block* currentBlock;// 当前站立的方块
} Player;

// 全局变量
GameState gameState = STATE_READY; //先让游戏处于准备状态
Player player;
Block blocks[MAX_BLOCKS];   //定义数组去存储方块
int blockCount = 0;       //方块的数量
int currentScore = 0;     //目前得分
int highScore = 0;        //最高得分
long long chargeStartTime = 0;   //用于后续的蓄力
int cameraX = 0;  // 关键：相机偏移量，实现画面滚动

// 函数声明
void InitGame(void);
void DrawGame(void);
void UpdateGame(double dt);
void GenerateNextBlock(Block* lastBlock);
void ResetPlayer(Block* startBlock);
void ResetGame(void);
void HandleInput(void);
int GetRand(int min, int max);
void LoadHighScore();
void SaveHighScore();
// 随机数生成器，返回（min，max）
int GetRand(int min, int max) {
    return rand() % (max - min + 1) + min;
}
// 变动点 A：读取函数
void LoadHighScore() {
    FILE* fp = fopen("record.dat", "rb"); // 基础知识：打开文件流
    if (fp != NULL) {          //读取成功
        fread(&highScore, sizeof(int), 1, fp); // 基础知识：二进制读取
        fclose(fp);
    }
}

// 变动点 B：保存函数
void SaveHighScore() {        
    if (currentScore > highScore) { // 只有破纪录才更新
        highScore = currentScore;     
        FILE* fp = fopen("record.dat", "wb"); // 基础知识：二进制写入
        if (fp != NULL) {
            fwrite(&highScore, sizeof(int), 1, fp);
            fclose(fp);
        }
    }
    /*printf("1111");*/
}
// 初始化游戏
void InitGame(void) {
    // 初始化图形窗口
    initgraph(WIN_WIDTH, WIN_HEIGHT);    //创建一个指定尺寸的图形窗口，并进入图形绘制模式。
    loadimage(&imgBackground, _T("bg.jpg"), WIN_WIDTH, WIN_HEIGHT); //加载图片文件，并显示在图形窗口中
    setbkcolor(RGB(240, 240, 240));     //设置图形窗口的背景颜色
    cleardevice();    //用当前背景色清空整个图形窗口
    srand((unsigned)time(NULL));    //用 “不断变化的系统时间” 作为种子，让每次运行程序的随机数序列都不同，实现 “真正的随机效果”。
    LoadHighScore();      //读取文件

    // 重置相机和方块
    cameraX = 0;
    blockCount = 0;

    // 初始化第一个方块（起点）
    blocks[blockCount].width = 100;
    blocks[blockCount].height = 30; 
    blocks[blockCount].x = WIN_WIDTH / 4;  // 初始位置在屏幕左侧
    blocks[blockCount].y = WIN_HEIGHT - 100;
    blocks[blockCount].color = GREEN;
    blockCount++;

    // 初始化小人位置
    player.size = 25;
    player.isJumping = 0;
    ResetPlayer(&blocks[0]);        //重置玩家到指定方块（&blocks[0]）

    // 生成接下来的方块
    Block* lastBlock = &blocks[0];   
    for (int i = 0; i < 8 && blockCount < MAX_BLOCKS; ++i) {
        GenerateNextBlock(lastBlock);           //循环8次，生成了9个方块，同时blockCount=9
        lastBlock = &blocks[blockCount - 1];    //lastBlock要指向最后一个生成的方块
    }


    // 1. 彻底清除之前的旧外号（防止多次打开报错）
    mciSendString(_T("close bgm"), NULL, 0, NULL);

    // 2. 核心：强制指定 type mpegvideo (这能让 MCI 调用 MP3 解码器)
    // 注意：文件名两边的 \" 是为了处理可能存在的空格
    MCIERROR err = mciSendString(_T("open \"bgm.wav\" type mpegvideo alias bgm"), NULL, 0, NULL);

    if (err == 0) {
        // 3. 打开成功才播放
        mciSendString(_T("play bgm repeat"), NULL, 0, NULL);
    }
    else {
        // 4. 如果还是失败，这回我们看看到底报什么错
        TCHAR buf[256];
        mciGetErrorString(err, buf, 256);
        MessageBox(NULL, buf, _T("MCI 最终报错"), MB_OK);
    }
}

// 生成新方块
void GenerateNextBlock(Block* lastBlock) {
    if (blockCount >= MAX_BLOCKS) return;

    Block* newBlock = &blocks[blockCount];   //将要生成的第一个方块占据数组的第一个空位

    // 随机宽度和高度
    newBlock->width = GetRand(50, 100);
    newBlock->height = 30;
    newBlock->color = RGB(GetRand(0, 255), GetRand(0, 255), GetRand(0, 255));

    // 随机距离和高度差
    int minDistance = 150;
    int maxDistance = 300;
    int distance = GetRand(minDistance, maxDistance);

    int maxOffset = 50;
    int yOffset = GetRand(-maxOffset, maxOffset);

    // 计算新方块的中心坐标
    newBlock->x = lastBlock->x + distance;
    newBlock->y = lastBlock->y+ yOffset;

    // 边界检查 (Y轴)
    if (newBlock->y > WIN_HEIGHT - newBlock->height / 2) {//防止新生成的块过低超出屏幕
        newBlock->y = WIN_HEIGHT - newBlock->height / 2;
    }
    else if (newBlock->y < WIN_HEIGHT / 2) {
        newBlock->y = WIN_HEIGHT / 2;//防止生成的块在视觉的太上方，导致没有操作空间
    }

    blockCount++;
}

// 重置玩家到指定方块，初始化小球位置时用到，将小球生成在第一个方块上。
void ResetPlayer(Block* startBlock) {   
    player.currentBlock = startBlock;
    player.x = startBlock->x;
    player.y = startBlock->y - startBlock->height / 2.0 - player.size / 2.0;//游戏进行初始化的时候，就是在第一块上，关键参数是y,这里y的计算方法是让块的坐标减去球的半径和块的半高
    player.vx = 0;
    player.vy = 0;
    player.isJumping = 0;
}

// 绘制游戏
void DrawGame(void) {
    //cleardevice();
   
    putimage(0, 0, &imgBackground);    //将预先加载好的图像显示在图形窗口的指定坐标位置
       

    // 启用双缓冲绘图，将图形一次性全部画出
    BeginBatchDraw();
    // --- 检查你的 DrawGame 函数内部是否有类似以下代码 ---

    settextstyle(20, 0, _T("Consolas")); // 基础：设置字体大小和样式
    settextcolor(BLACK);                 // 设置文字颜色

    TCHAR s[50]; // 基础：定义一个字符数组作为缓冲区（Buffer）

    // 核心点：将变量 currentScore 和 highScore 格式化进字符串 s 中
    // %d 是整数占位符
    //把 currentScore 和 highScore 的数值拼接到 Score: X Best: Y 格式的字符串中，并存入数组 s。
    _stprintf_s(s, _T("Score: %d  Best: %d"), currentScore, highScore);

    // 将生成的字符串 s 画在屏幕的 (20, 20) 坐标处
    outtextxy(20, 20, s);

    // 绘制方块（关键：减去相机偏移实现滚动）
    for (int i = 0; i < blockCount; i++) {
        Block* block = &blocks[i];

        // 只绘制在屏幕范围内的方块，提高效率
        int screenX = block->x - cameraX;
        if (screenX + block->width / 2 >= 0 && screenX - block->width / 2 <= WIN_WIDTH) {//卷轴体系，只要方块的右边缘或左边缘在卷轴展示的空间内，才开始绘图
            setfillcolor(block->color);
            solidrectangle(//不带边框的矩形
                screenX - block->width / 2,//相机系统中的坐标减去半宽，半高
                block->y - block->height / 2,
                screenX + block->width / 2,
                block->y + block->height / 2//绘制的大小
            );
        }
    }

    // 绘制小人（同样减去相机偏移）
    setfillcolor(RED);
    solidcircle((int)(player.x - cameraX), (int)player.y, player.size / 2);

    // 绘制蓄力提示
    if (gameState == STATE_CHARGING) {
        double chargeTime = (double)(GetTickCount64() - chargeStartTime) / 1000.0;   //蓄力时间
        if (chargeTime > MAX_JUMP_TIME) chargeTime = MAX_JUMP_TIME;   //限制最大值

        // 绘制蓄力线
        int startX = (int)(player.x - cameraX);
        int startY = (int)player.y;
        int endX = startX + (int)(chargeTime * 50);
        int endY = startY - (int)(chargeTime * 50);//所以绘图出来是一个45度的线

        setlinecolor(BLACK);
        line(startX, startY, endX, endY);//绘制线，这是直线
        line(endX, endY, endX , endY +5);//这是那个最上面的箭头
        line(endX, endY, endX -5, endY );
    }

    // 绘制得分
    settextstyle(30, 0, _T("宋体"));
    settextcolor(BLACK);
    outtextxy(WIN_WIDTH - 200, 50, _T("Score:"));

    TCHAR scoreStr[20];
    _stprintf_s(scoreStr, _T("%d"), currentScore);  //把 currentScore 的数值（比如 88）转换成对应的字符串（"88"），并保存到 scoreStr 中。
    outtextxy(WIN_WIDTH - 100, 50, scoreStr);   //分数文本显示在固定位置

    // 绘制游戏状态提示
    if (gameState == STATE_READY) {
        outtextxy(WIN_WIDTH / 2 - 100, WIN_HEIGHT / 2, _T("Click to Jump!"));
    }
    else if (gameState == STATE_GAMEOVER) {
        outtextxy(WIN_WIDTH / 2 - 150, WIN_HEIGHT / 2, _T("Game Over! Press R to Restart"));
    }

   
   // // --- 调试辅助线 ---
   //// 1. 画出小人的逻辑判定范围（两条红线，夹在中间就是身体范围）
   // setlinecolor(RED);
   // // 左边界
   // line((int)(player.x - player.size * 0.4 - cameraX), 0, (int)(player.x - player.size * 0.4 - cameraX), WIN_HEIGHT);
   // // 右边界
   // line((int)(player.x + player.size * 0.4 - cameraX), 0, (int)(player.x + player.size * 0.4 - cameraX), WIN_HEIGHT);

   // // 2. 画出下一个目标方块的接住范围（绿色框）
   // // 我们需要重新算一下谁是目标，简单起见，我们画出屏幕内所有方块的有效范围
   // setlinecolor(GREEN);
   // for (int i = 0; i < blockCount; i++) {
   //     int sx = blocks[i].x - cameraX; // 屏幕坐标X
   //     // 左边缘
   //     line(sx - blocks[i].width / 2, blocks[i].y - blocks[i].height / 2, sx - blocks[i].width / 2, blocks[i].y);
   //     // 右边缘
   //     line(sx + blocks[i].width / 2, blocks[i].y - blocks[i].height / 2, sx + blocks[i].width / 2, blocks[i].y);
   // }
   // // 结束双缓冲绘图
    FlushBatchDraw();
}



void UpdateGame(double dt) {
    static int jumpJustStarted = 1;   //标记跳跃动作的 “启动瞬间”，避免跳跃过程中重复触发跳跃逻辑（比如按住跳跃键时不会一直跳）。

    switch (gameState) {
    case STATE_JUMPING: {
        // 1. 物理运动计算
        player.x += player.vx * dt;
        player.y += player.vy * dt;
        player.vy += GRAVITY * dt;//初速度在此坐标下最初是负的

        // 2. 只有在下落过程才进行碰撞检测 (vy > 0)
        if (player.vy > 0) {
            // 安全检查
            if (blockCount == 0) { gameState = STATE_GAMEOVER; return; }

            // 寻找当前方块的索引，便于找到当前方块和下一方块
            int currentIndex = -1;
            for (int i = 0; i < blockCount; i++) {
                if (&blocks[i] == player.currentBlock) {
                    currentIndex = i;
                    break;
                }
            }
            
            if (currentIndex < 0) return; // 异常保护

            // 同时检测“当前方块”和“下一方块” ---
            Block* targetBlock = NULL;
            Block* currentBlockObj = &blocks[currentIndex];
            /*
            Block* nextBlockObj = (currentIndex + 1 < blockCount) ? &blocks[currentIndex + 1] : NULL;
            */
            // 确保当前索引有效，且下一个索引在数组范围内
            if (currentIndex + 1 >= MAX_BLOCKS) {
                // 如果即将访问到数组尽头，强制游戏结束或重置
                gameState = STATE_GAMEOVER;
                return;
            }
            Block* nextBlockObj = &blocks[currentIndex + 1]; // 直接访问，不置为NULL

            // 定义检测逻辑：检查是否落在某个方块上
            // 修正 B：增加容错范围，允许小人边缘触碰 (player.size * 0.4 稍微收一点点，比纯中心判定友好)
            float hitTolerance = player.size * 0.5f;

            // 1. 先检查是不是跳到了【下一个方块】（得分！）
            if (nextBlockObj) {
                float platformTop = nextBlockObj->y - nextBlockObj->height / 2.0f;
                // 只有当脚底 (y + size/2) 穿过平台表面时才判定
                if (player.y + player.size / 2 >= platformTop && player.y + player.size / 2 <= platformTop + 50) { // +30防止穿模太深
                    // X轴判定
                    if (player.x + hitTolerance >= nextBlockObj->x - nextBlockObj->width / 2 &&
                        player.x - hitTolerance <= nextBlockObj->x + nextBlockObj->width / 2) {

                        // === 成功落地逻辑 ===
                        currentScore++;
                        // 中心点奖励
                        if (fabs(player.x - nextBlockObj->x) < nextBlockObj->width * 0.1) currentScore += 2;

                        // 更新位置
                        player.currentBlock = nextBlockObj;
                        player.y = platformTop - player.size / 2; // 修正高度，贴合表面

                        // --- 存档修正：只在得分时保存 ---
                        SaveHighScore();

                        // 相机与地图更新逻辑 (保持你原来的不变)
                        player.isJumping = 0;
                        player.vx = 0; player.vy = 0;

                        cameraX = nextBlockObj->x - WIN_WIDTH / 2;

                        // 移除旧方块逻辑...当块的世界坐标小于屏幕坐标减去块的长度之后，块就不会出现在屏幕之中了，为了对内存的更好管理，将屏幕中的方块覆盖之前方块，同时每次都要检测
                        //保证不会和当前块冲突

                        int firstVisibleIndex = 0;
                        while (firstVisibleIndex < blockCount &&
                            blocks[firstVisibleIndex].x - cameraX < -blocks[firstVisibleIndex].width) {
                            firstVisibleIndex++;
                        }
                        //当跳过n个方块后，将后续方块在数组中向前移动并覆盖原先的方块
                       /* if (firstVisibleIndex > 0) {
                            int moveCount = blockCount - firstVisibleIndex;
                            for (int i = 0; i < moveCount; i++) blocks[i] = blocks[firstVisibleIndex + i];
                            blockCount = moveCount;
                            player.currentBlock = &blocks[0];
                        }*/
                        // 在 UpdateGame 的数组平移代码块里：
                        if (firstVisibleIndex > 0) {
                            // 1. 先算出小人原本是在数组的第几个位置
                            int oldIndex = -1;
                            for (int k = 0; k < blockCount; k++) {
                                if (player.currentBlock == &blocks[k]) {
                                    oldIndex = k;
                                    break;
                                }
                            }

                            // 2. 执行平移
                            int moveCount = blockCount - firstVisibleIndex;
                            for (int i = 0; i < moveCount; i++) blocks[i] = blocks[firstVisibleIndex + i];
                            blockCount = moveCount;

                            // 3. 核心修复：更新指针！
                            // 如果小人之前在第 5 个，平移了 3 个，那他现在应该在第 5-3 = 2 个
                            if (oldIndex >= firstVisibleIndex) {
                                player.currentBlock = &blocks[oldIndex - firstVisibleIndex];
                            }
                            else {
                                // 如果小人脚下的方块都被移出屏幕了（不应该发生），那就重置到第一个
                                player.currentBlock = &blocks[0];
                            }
                        }

                        // 生成新方块，保证方块在屏幕中的数量足够
                        while (blockCount < 10 && blockCount < MAX_BLOCKS) {
                            GenerateNextBlock(&blocks[blockCount - 1]);
                        }
                        //跳完之后，改变状态
                        gameState = STATE_READY;
                        jumpJustStarted = 1;
                        return;
                    }
                }
            }

            // 2. 如果没落在下一个，检查是不是落回【当前方块】（安全，但不得分）
            //与上述代码next不冲突，在if中还会进行检测，满足坐标条件才可
            if (currentBlockObj) {
                float platformTop = currentBlockObj->y - currentBlockObj->height / 2.0f;
                // 高度检测
                if (player.y + player.size / 2 >= platformTop && player.y + player.size / 2 <= platformTop + 50) {
                    // X轴检测
                    if (player.x + hitTolerance >= currentBlockObj->x - currentBlockObj->width / 2 &&
                        player.x - hitTolerance <= currentBlockObj->x + currentBlockObj->width / 2) {

                        // 落回原处：重置状态，不得分
                        player.y = platformTop - player.size / 2;
                        player.isJumping = 0;
                        player.vx = 0; player.vy = 0;
                        gameState = STATE_READY;
                        jumpJustStarted = 1;
                        return;
                    }
                }
            }

            // 3. 死亡检测：如果以上都没接住，且掉得太深了
            // 只有当掉落高度超过屏幕下方，或者明显低于下一个方块时才判死
            // 为了防止误判，我们简单点：掉出屏幕下沿必定死
            if (player.y > WIN_HEIGHT) {
                gameState = STATE_GAMEOVER;
                jumpJustStarted = 1;
            }
            // 或者：如果已经落得比目标方块还低很多，且没在方块上 -> 死
            else if (nextBlockObj && player.y > nextBlockObj->y + 60) {
                gameState = STATE_GAMEOVER;
                jumpJustStarted = 1;
            }
        }
        break;
    }
    default:
        break;
    }
}
// 重置游戏
void ResetGame(void) {
    // 清空方块
    blockCount = 0;

    // 重置分数和相机
    currentScore = 0;
    cameraX = 0;

    // 重新初始化游戏
    InitGame();

    // 确保游戏状态回到准备阶段
    gameState = STATE_READY;
}

// 处理输入
void HandleInput(void) {
    ExMessage msg;
    while (peekmessage(&msg, EX_MOUSE | EX_KEY)) {    
        switch (gameState) {
        case STATE_READY:
            if ((msg.message == WM_LBUTTONDOWN) ||
                (msg.message == WM_KEYDOWN && msg.vkcode == VK_SPACE)) {
                gameState = STATE_CHARGING;
                chargeStartTime = GetTickCount64();
            }
            break;

        case STATE_CHARGING:
            if ((msg.message == WM_LBUTTONUP) ||
                (msg.message == WM_KEYUP && msg.vkcode == VK_SPACE)) {
                double chargeTime = (double)(GetTickCount64() - chargeStartTime) / 1000.0;
                if (chargeTime > MAX_JUMP_TIME) chargeTime = MAX_JUMP_TIME;

                // 计算跳跃初速度
                double velocity = chargeTime *JUMP_VELOCITY_SCALE;
                player.vx = velocity;
                player.vy = -velocity;
                player.isJumping = 1;
                gameState = STATE_JUMPING;
            }
            break;

        case STATE_GAMEOVER:
            if (msg.message == WM_KEYUP && msg.vkcode == 'R') {
                ResetGame();
            }
            break;
        }
    }
}

// 主函数
int main() {
    InitGame();   

    long long lastTime = GetTickCount64();
    long long currentTime;
    double dt;

    while (1) {
        HandleInput();

        currentTime = GetTickCount64();
        dt = (double)(currentTime - lastTime) / 1000.0;
        lastTime = currentTime;

        UpdateGame(dt);
        DrawGame();

        Sleep(16);
    }

    closegraph();
    return 0;
}