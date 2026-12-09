#include<stdio.h>
#include<time.h>
#include<stdlib.h>
#include<unistd.h>    // Sleep 대신 usleep 사용을 위함
#include<termios.h>   // kbhit, getch 구현을 위함
#include<fcntl.h>     // 비동기 키 입력을 위함
#include<signal.h>  

#define LEFT 68   // 리눅스 방향키 (작동 방식에 맞춰 보정)
#define RIGHT 67  
#define UP 65     
#define DOWN 66   
#define SPACE 32  // hard drop
#define p 112     // 일시정지 
#define P 80      // 일시정지
#define ESC 27    // 게임종료 
 
#define false 0
#define true 1
 
#define ACTIVE_BLOCK -2 
#define CEILLING -1     
#define EMPTY 0         
#define WALL 1
#define INACTIVE_BLOCK 2 
 
#define MAIN_X 11 
#define MAIN_Y 23 
#define MAIN_X_ADJ 3 
#define MAIN_Y_ADJ 1 
 
#define STATUS_X_ADJ MAIN_X_ADJ+MAIN_X+1 
 
int STATUS_Y_GOAL; 
int STATUS_Y_LEVEL; 
int STATUS_Y_SCORE; 
 
int blocks[7][4][4][4]={
{{0,0,0,0,0,1,1,0,0,1,1,0,0,0,0,0},{0,0,0,0,0,1,1,0,0,1,1,0,0,0,0,0},
 {0,0,0,0,0,1,1,0,0,1,1,0,0,0,0,0},{0,0,0,0,0,1,1,0,0,1,1,0,0,0,0,0}},
{{0,0,0,0,0,0,0,0,1,1,1,1,0,0,0,0},{0,1,0,0,0,1,0,0,0,1,0,0,0,1,0,0},
 {0,0,0,0,0,0,0,0,1,1,1,1,0,0,0,0},{0,1,0,0,0,1,0,0,0,1,0,0,0,1,0,0}},
{{0,0,0,0,1,1,0,0,0,1,1,0,0,0,0,0},{0,0,0,0,0,0,1,0,0,1,1,0,0,1,0,0},
 {0,0,0,0,1,1,0,0,0,1,1,0,0,0,0,0},{0,0,0,0,0,0,1,0,0,1,1,0,0,1,0,0}},
{{0,0,0,0,0,1,1,0,1,1,0,0,0,0,0,0},{0,0,0,0,1,0,0,0,1,1,0,0,0,1,0,0},
 {0,0,0,0,0,1,1,0,1,1,0,0,0,0,0,0},{0,0,0,0,1,0,0,0,1,1,0,0,0,1,0,0}},
{{0,0,0,0,0,0,1,0,1,1,1,0,0,0,0,0},{0,0,0,0,1,1,0,0,0,1,0,0,0,1,0,0},
 {0,0,0,0,0,0,0,0,1,1,1,0,1,0,0,0},{0,0,0,0,0,1,0,0,0,1,0,0,0,1,1,0}},
{{0,0,0,0,1,0,0,0,1,1,1,0,0,0,0,0},{0,0,0,0,0,1,0,0,0,1,0,0,1,1,0,0},
 {0,0,0,0,0,0,0,0,1,1,1,0,0,0,1,0},{0,0,0,0,0,1,1,0,0,1,0,0,0,1,0,0}},
{{0,0,0,0,0,1,0,0,1,1,1,0,0,0,0,0},{0,0,0,0,0,1,0,0,0,1,1,0,0,1,0,0},
 {0,0,0,0,0,0,0,0,1,1,1,0,0,1,0,0},{0,0,0,0,0,1,0,0,1,1,0,0,0,1,0,0}}
}; 
 
int b_type; 
int b_rotation; 
int b_type_next; 
 
int main_org[MAIN_Y][MAIN_X]; 
int main_cpy[MAIN_Y][MAIN_X]; 
                              
int bx,by; 
 
int key; 
 
int speed; 
int level; 
int level_goal; 
int cnt; 
int score; 
int last_score=0; 
int best_score=0; 
 
int new_block_on=0; 
int crush_on=0; 
int level_up_on=0; 
int space_key_on=0; 
 
void title(void); 
void reset(void); 
void reset_main(void); 
void reset_main_cpy(void); 
void draw_map(void); 
void draw_main(void); 
void new_block(void); 
void check_key(void); 
void drop_block(void); 
int check_crush(int bx, int by, int rotation); 
void move_block(int dir); 
void check_line(void); 
void check_level_up(void); 
void check_game_over(void); 
void pause_game(void);

// 리눅스용 밀리초 단위 대기 함수 (windows.h의 Sleep 대체)
void LinuxSleep(int msec) {
    usleep(msec * 1000);
}

// 리눅스용 화면 커서 이동 함수 (ANSI 이스케이프 코드 사용)
void gotoxy(int x, int y) { 
    printf("\033[%d;%dH", y, 2 * x + 1);
    fflush(stdout);
}
 
typedef enum { NOCURSOR, SOLIDCURSOR, NORMALCURSOR } CURSOR_TYPE; 
// 리눅스용 커서 표시/숨김 함수
void setcursortype(CURSOR_TYPE c){ 
     switch (c) {
     case NOCURSOR:
          printf("\033[?25l"); // 커서 숨기기
          break;
     case SOLIDCURSOR:
     case NORMALCURSOR:
          printf("\033[?25h"); // 커서 보이기
          break;
     }
     fflush(stdout);
}

// 리눅스용 conio.h 대체 함수들 (getch, kbhit)
int getch(void) {
    struct termios oldt, newt;
    int ch;
    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    newt.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);
    ch = getchar();
    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    return ch;
}

int kbhit(void) {
    struct termios oldt, newt;
    int ch;
    int oldf;
    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    newt.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);
    oldf = fcntl(STDIN_FILENO, F_GETFL, 0);
    fcntl(STDIN_FILENO, F_SETFL, oldf | O_NONBLOCK);
    ch = getchar();
    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    fcntl(STDIN_FILENO, F_SETFL, oldf);
    if(ch != EOF) {
        ungetc(ch, stdin);
        return 1;
    }
    return 0;
}

void restore_terminal(void) {
    system("stty echo");
    setcursortype(NORMALCURSOR);
}

void handle_sigint(int sig) {
    exit(0);
}
 
int main(){
    int i;
    
    // 프로그램 시작 시 터미널 에코(화면 출력) 기능 강제로 끄기
    system("stty -echo"); 
    atexit(restore_terminal); 
    signal(SIGINT, handle_sigint);
    srand((unsigned)time(NULL)); 
    setcursortype(NOCURSOR); 
    title(); 
    reset(); 
    
    while(1){
        for(i=0;i<5;i++){ 
            check_key(); 
            draw_main(); 
            LinuxSleep(speed); 
            if(crush_on&&check_crush(bx,by+1, b_rotation)==false) LinuxSleep(100);
                                                 
            if(space_key_on==1) { 
                space_key_on=0;
                break;
            }
        }
        drop_block(); 
        check_level_up(); 
        check_game_over(); 
        if(new_block_on==1) new_block(); 
    }
}
 
void title(void){
int x=5; 
int y=4; 
int cnt; 
    
    printf("\033[H\033[J"); // 화면 클리어
    gotoxy(x,y+0);printf("■□□□■■■□□■■□□■■");LinuxSleep(100);
    gotoxy(x,y+1);printf("■■■□  ■□□    ■■□□■");LinuxSleep(100);
    gotoxy(x,y+2);printf("□□□■              □■  ■");LinuxSleep(100);
    gotoxy(x,y+3);printf("■■□■■  □  ■  □□■□□");LinuxSleep(100);
    gotoxy(x,y+4);printf("■■  ■□□□■■■□■■□□");LinuxSleep(100);
    gotoxy(x,y+5);printf("      muyaho");LinuxSleep(100);
    gotoxy(x+5,y+2);printf("T E T R I S");LinuxSleep(100);
    gotoxy(x,y+7);printf("Please Enter Any Key to Start..");
    gotoxy(x,y+9); printf("  △   : Shift");     
    gotoxy(x,y+10); printf("◁  ▷ : Left / Right");     
    gotoxy(x,y+11); printf("  ▽   : Soft Drop");
    gotoxy(x,y+12); printf(" SPACE : Hard Drop"); 
    gotoxy(x,y+13); printf("   P   : Pause"); 
    gotoxy(x,y+14); printf("  ESC  : Quit");  
    gotoxy(x,y+16); printf("BONUS FOR HARD DROPS / COMBOS"); 
    
    for(cnt=0;;cnt++){ 
        if(kbhit()) break; 
        if(cnt%200==0){gotoxy(x+4,y+1);printf("★");}       
        if((cnt%200-100)==0){gotoxy(x+4,y+1);printf("  ");} 
        if((cnt%350)==0){gotoxy(x+13,y+2);printf("☆");} 
        if((cnt%350-100)==0){gotoxy(x+13,y+2);printf("  ");}
        LinuxSleep(10); 
        }
        
    while (kbhit()) getch(); 
}
 
void reset(void){
    FILE *file=fopen("score.dat", "rt"); 
    if(file==0){best_score=0;} 
    else {
        if(fscanf(file,"%d", &best_score) == EOF) best_score = 0;
        fclose(file); 
    }
        
    level=1;  
    score=0;
    level_goal=1000;
    key=0;
    crush_on=0;
    cnt=0;
    speed=100;
    
    printf("\033[H\033[J"); // 리눅스 화면 지우기 (system("cls") 대체)
    reset_main(); 
    draw_map(); 
    draw_main(); 

    b_type_next=rand()%7; 
    new_block(); 
}
 
void reset_main(void){ 
    int i,j;
    for(i=0;i<MAIN_Y;i++){ 
        for(j=0;j<MAIN_X;j++){
            main_org[i][j]=0;
            main_cpy[i][j]=100;
        }
    }    
    for(j=1;j<MAIN_X;j++){ 
        main_org[3][j]=CEILLING;
    }
    for(i=1;i<MAIN_Y-1;i++){ 
        main_org[i][0]=WALL;
        main_org[i][MAIN_X-1]=WALL;
    }
    for(j=0;j<MAIN_X;j++){ 
        main_org[MAIN_Y-1][j]=WALL;
    }
}
 
void reset_main_cpy(void){ 
    int i, j;
    for(i=0;i<MAIN_Y;i++){         
        for(j=0;j<MAIN_X;j++){  
            main_cpy[i][j]=100;
        }
    }    
}
 
void draw_map(void){ 
int y=3;             
    gotoxy(STATUS_X_ADJ, STATUS_Y_LEVEL=y); printf(" LEVEL : %5d", level); 
    gotoxy(STATUS_X_ADJ, STATUS_Y_GOAL=y+1); printf(" GOAL  : %5d", 10-cnt);
    gotoxy(STATUS_X_ADJ, y+2); printf("+-  N E X T  -+ ");
    gotoxy(STATUS_X_ADJ, y+3); printf("|             | ");
    gotoxy(STATUS_X_ADJ, y+4); printf("|             | ");
    gotoxy(STATUS_X_ADJ, y+5); printf("|             | ");
    gotoxy(STATUS_X_ADJ, y+6); printf("|             | ");
    gotoxy(STATUS_X_ADJ, y+7); printf("+-- -  -  - --+ "); 
    gotoxy(STATUS_X_ADJ, y+8); printf(" YOUR SCORE :");     
    gotoxy(STATUS_X_ADJ, STATUS_Y_SCORE=y+9); printf("        %6d", score); 
    gotoxy(STATUS_X_ADJ, y+10); printf(" LAST SCORE :");     
    gotoxy(STATUS_X_ADJ, y+11); printf("        %6d", last_score);     
    gotoxy(STATUS_X_ADJ, y+12); printf(" BEST SCORE :");     
    gotoxy(STATUS_X_ADJ, y+13); printf("        %6d", best_score);     
    gotoxy(STATUS_X_ADJ, y+15); printf("  △   : Shift        SPACE : Hard Drop");     
    gotoxy(STATUS_X_ADJ, y+16); printf("◁  ▷ : Left / Right   P   : Pause");     
    gotoxy(STATUS_X_ADJ, y+17); printf("  ▽   : Soft Drop     ESC  : Quit");
    gotoxy(STATUS_X_ADJ, y+20);printf("muyaho");
}
 
void draw_main(void){ 
    int i, j;    
    for(j=1;j<MAIN_X-1;j++){ 
        if(main_org[3][j]==EMPTY) main_org[3][j]=CEILLING;
    }
    for(i=0;i<MAIN_Y;i++){
        for(j=0;j<MAIN_X;j++){
            if(main_cpy[i][j]!=main_org[i][j]){ 
            gotoxy(MAIN_X_ADJ+j,MAIN_Y_ADJ+i); 
                switch(main_org[i][j]){
                    case EMPTY: 
                        printf("  ");
                        break;
                    case CEILLING: 
                        printf(". ");
                        break;
                    case WALL: 
                        printf("▩"); 
                        break;
                    case INACTIVE_BLOCK: 
                        printf("□");
                        break;
                    case ACTIVE_BLOCK: 
                        printf("■");
                        break;    
                }    
            }
        }
    }
    for(i=0;i<MAIN_Y;i++){ 
        for(j=0;j<MAIN_X;j++){
            main_cpy[i][j]=main_org[i][j];
        }
    }
}
 
void new_block(void){ 
    int i, j;    
    bx=(MAIN_X/2)-1; 
    by=0;  
    b_type=b_type_next; 
    b_type_next=rand()%7; 
    b_rotation=0;  
    new_block_on=0; 
    
    for(i=0;i<4;i++){ 
        for(j=0;j<4;j++){
            if(blocks[b_type][b_rotation][i][j]==1) main_org[by+i][bx+j]=ACTIVE_BLOCK;
        }
    }
    for(i=1;i<3;i++){ 
        for(j=0;j<4;j++){
            if(blocks[b_type_next][0][i][j]==1) {
                gotoxy(STATUS_X_ADJ+2+j,i+6);
                printf("■");
            }
            else{
                gotoxy(STATUS_X_ADJ+2+j,i+6);
                printf("  ");
            }
        }
    }
}
 
void check_key(void){
    key = 0; 
    if(kbhit()){ 
        key = getch(); 
        
        // 1. ESC (27) 신호가 들어왔을 때
        if(key == 27){ 
            // 리눅스 방향키는 ESC 다음에 바로 '['문자가 연이어 들어옵니다.
            if(kbhit()) {
                int next1 = getch(); // '[' 문자 소비
                if(next1 == '[') {
                    if(kbhit()) {
                        key = getch(); // 실제 방향키 값 수신 (65, 66, 67, 68)
                        switch(key){
                            case LEFT: 
                                if(check_crush(bx-1, by, b_rotation) == true) move_block(LEFT); 
                                break;                            
                            case RIGHT: 
                                if(check_crush(bx+1, by, b_rotation) == true) move_block(RIGHT);
                                break;
                            case DOWN: 
                                if(check_crush(bx, by+1, b_rotation) == true) move_block(DOWN);
                                break;
                            case UP: 
                                if(check_crush(bx, by, (b_rotation+1)%4) == true) move_block(UP); 
                                else if(crush_on == 1 && check_crush(bx, by-1, (b_rotation+1)%4) == true) move_block(100);     
                                break;
                        }
                    }
                }
            } else {
                // 뒤따라오는 신호가 없다면 사용자가 진짜 단독으로 ESC 키를 누른 것임 -> 게임 종료
                printf("\033[H\033[J");
                setcursortype(NORMALCURSOR);
                exit(0);
            }
        }
        // 2. 일반 키(스페이스바, P 등) 입력 처리
        else { 
            switch(key){
                case SPACE: 
                    space_key_on = 1; 
                    while(crush_on == 0){ 
                        drop_block();
                        score += level; 
                        gotoxy(STATUS_X_ADJ, STATUS_Y_SCORE); printf("        %6d", score); 
                    }
                    break;
                case P: 
                case p: 
                    pause_game(); 
                    break;
            }
        }
    }
    // 기존의 무조건 버퍼를 비우던 while(kbhit()) getch(); 문을 제거하거나 
    // 키 입력 처리가 완전히 끝난 시점에만 제한적으로 찌꺼기를 지우도록 합니다.
}
void drop_block(void){
    int i,j;
    if(crush_on&&check_crush(bx,by+1, b_rotation)==true) crush_on=0; 
    if(crush_on&&check_crush(bx,by+1, b_rotation)==false){ 
        for(i=0;i<MAIN_Y;i++){ 
            for(j=0;j<MAIN_X;j++){
                if(main_org[i][j]==ACTIVE_BLOCK) main_org[i][j]=INACTIVE_BLOCK;
            }
        }
        crush_on=0; 
        check_line(); 
        new_block_on=1; 
        return; 
    }
    if(check_crush(bx,by+1, b_rotation)==true) move_block(DOWN); 
    if(check_crush(bx,by+1, b_rotation)==false) crush_on++; 
}
 
int check_crush(int bx, int by, int b_rotation){ 
    int i,j;
    for(i=0;i<4;i++){
        for(j=0;j<4;j++){ 
            if(blocks[b_type][b_rotation][i][j]==1&&main_org[by+i][bx+j]>0) return false;
        }
    }    
    return true; 
}
 
void move_block(int dir){ 
    int i,j;
    switch(dir){
        case LEFT: 
            for(i=0;i<4;i++){ 
                for(j=0;j<4;j++){
                    // ACTIVE_BLOCK인 경우에만 지우도록 수정
                    if(blocks[b_type][b_rotation][i][j]==1 && main_org[by+i][bx+j]==ACTIVE_BLOCK) main_org[by+i][bx+j]=EMPTY;
                }
            }
            for(i=0;i<4;i++){ 
                for(j=0;j<4;j++){
                    if(blocks[b_type][b_rotation][i][j]==1) main_org[by+i][bx+j-1]=ACTIVE_BLOCK;
                }
            }
            bx--; 
            break;
        case RIGHT:    
            for(i=0;i<4;i++){
                for(j=0;j<4;j++){
                    // ACTIVE_BLOCK인 경우에만 지우도록 수정
                    if(blocks[b_type][b_rotation][i][j]==1 && main_org[by+i][bx+j]==ACTIVE_BLOCK) main_org[by+i][bx+j]=EMPTY;
                }
            }
            for(i=0;i<4;i++){
                for(j=0;j<4;j++){
                    if(blocks[b_type][b_rotation][i][j]==1) main_org[by+i][bx+j+1]=ACTIVE_BLOCK;
                }
            }
            bx++;        
            break;
        case DOWN:    
            for(i=0;i<4;i++){
                for(j=0;j<4;j++){
                    // ACTIVE_BLOCK인 경우에만 지우도록 수정
                    if(blocks[b_type][b_rotation][i][j]==1 && main_org[by+i][bx+j]==ACTIVE_BLOCK) main_org[by+i][bx+j]=EMPTY;
                }
            }
            for(i=0;i<4;i++){
                for(j=0;j<4;j++){
                    if(blocks[b_type][b_rotation][i][j]==1) main_org[by+i+1][bx+j]=ACTIVE_BLOCK;
                }
            }
            by++;        
            break;
        case UP: 
            for(i=0;i<4;i++){ 
                for(j=0;j<4;j++){
                    // ACTIVE_BLOCK인 경우에만 지우도록 수정
                    if(blocks[b_type][b_rotation][i][j]==1 && main_org[by+i][bx+j]==ACTIVE_BLOCK) main_org[by+i][bx+j]=EMPTY;
                }
            }
            b_rotation=(b_rotation+1)%4; 
            for(i=0;i<4;i++){ 
                for(j=0;j<4;j++){
                    if(blocks[b_type][b_rotation][i][j]==1) main_org[by+i][bx+j]=ACTIVE_BLOCK;
                }
            }
            break;
        case 100: 
            for(i=0;i<4;i++){
                for(j=0;j<4;j++){
                    // ACTIVE_BLOCK인 경우에만 지우도록 수정
                    if(blocks[b_type][b_rotation][i][j]==1 && main_org[by+i][bx+j]==ACTIVE_BLOCK) main_org[by+i][bx+j]=EMPTY;
                }
            }
            b_rotation=(b_rotation+1)%4;
            for(i=0;i<4;i++){
                for(j=0;j<4;j++){
                    if(blocks[b_type][b_rotation][i][j]==1) main_org[by+i-1][bx+j]=ACTIVE_BLOCK;
                }
            }
            by--;
            break;
    }
}
 
void check_line(void){
    int i, j, k, l;
    int block_amount; 
    int combo=0; 
    
    for(i=MAIN_Y-2;i>3;){ 
        block_amount=0; 
        for(j=1;j<MAIN_X-1;j++){ 
            if(main_org[i][j]>0) block_amount++;
        }
        if(block_amount==MAIN_X-2){ 
            if(level_up_on==0){ 
                score+=100*level; 
                cnt++; 
                combo++; 
            }
            for(k=i;k>1;k--){ 
                for(l=1;l<MAIN_X-1;l++){
                    if(main_org[k-1][l]!=CEILLING) main_org[k][l]=main_org[k-1][l];
                    if(main_org[k-1][l]==CEILLING) main_org[k][l]=EMPTY; 
                }
            }
        }
        else i--;
    }
    if(combo){ 
        if(combo>1){ 
            gotoxy(MAIN_X_ADJ+(MAIN_X/2)-1,MAIN_Y_ADJ+by-2);printf("%d COMBO!",combo);
            fflush(stdout);
            LinuxSleep(500);
            score+=(combo*level*100);
            reset_main_cpy(); 
        }
        gotoxy(STATUS_X_ADJ, STATUS_Y_GOAL); printf(" GOAL  : %5d", (cnt<=10)?10-cnt:0);
        gotoxy(STATUS_X_ADJ, STATUS_Y_SCORE); printf("        %6d", score);    
    }
}
 
void check_level_up(void){
    int i, j;
    if(cnt>=10){ 
        draw_main();
        level_up_on=1; 
        level+=1; 
        cnt=0;   
    
        for(i=0;i<4;i++){
            gotoxy(MAIN_X_ADJ+(MAIN_X/2)-3,MAIN_Y_ADJ+4);
            printf("             ");
            gotoxy(MAIN_X_ADJ+(MAIN_X/2)-2,MAIN_Y_ADJ+6);
            printf("             ");
            LinuxSleep(200);
            
            gotoxy(MAIN_X_ADJ+(MAIN_X/2)-3,MAIN_Y_ADJ+4);
            printf("☆LEVEL UP!☆");
            gotoxy(MAIN_X_ADJ+(MAIN_X/2)-2,MAIN_Y_ADJ+6);
            printf("☆SPEED UP!☆");
            LinuxSleep(200);
        }
        reset_main_cpy(); 
        
        for(i=MAIN_Y-2;i>MAIN_Y-2-(level-1);i--){ 
            for(j=1;j<MAIN_X-1;j++){
                main_org[i][j]=INACTIVE_BLOCK; 
                gotoxy(MAIN_X_ADJ+j,MAIN_Y_ADJ+i); 
                printf("★");
                LinuxSleep(20);
            }
        }
        LinuxSleep(100); 
        check_line(); 
        switch(level){ 
            case 2:  speed=100;  break;
            case 3:  speed=100;  break;
            case 4:  speed=100;  break;
            case 5:  speed=100;   break;
            case 6:  speed=100;   break;
            case 7:  speed=100;   break;
            case 8:  speed=100;   break;
            case 9:  speed=100;   break;
            default: speed=100;   break;
        }    
        level_up_on=0; 
        gotoxy(STATUS_X_ADJ, STATUS_Y_LEVEL); printf(" LEVEL : %5d", level); 
        gotoxy(STATUS_X_ADJ, STATUS_Y_GOAL); printf(" GOAL  : %5d", 10-cnt); 
    }
}
 
void check_game_over(void){ 
    int i;
    int x=5;
    int y=5;
    
    for(i=1;i<MAIN_X-2;i++){
        if(main_org[3][i]>0){ 
            gotoxy(x,y+0); printf("▤▤▤▤▤▤▤▤▤▤▤▤▤▤▤▤▤"); 
            gotoxy(x,y+1); printf("▤                              ▤");
            gotoxy(x,y+2); printf("▤  +-----------------------+   ▤");
            gotoxy(x,y+3); printf("▤  |  G A M E  O V E R..   |   ▤");
            gotoxy(x,y+4); printf("▤  +-----------------------+   ▤");
            gotoxy(x,y+5); printf("▤   YOUR SCORE: %6d         ▤",score);
            gotoxy(x,y+6); printf("▤                              ▤");
            gotoxy(x,y+7); printf("▤  Press any key to restart..  ▤");
            gotoxy(x,y+8); printf("▤                              ▤");
            gotoxy(x,y+9); printf("▤▤▤▤▤▤▤▤▤▤▤▤▤▤▤▤▤");
            last_score=score; 
            
            if(score>best_score){ 
                FILE* file=fopen("score.dat", "wt"); 
                gotoxy(x,y+6); printf("▤  ★★★ BEST SCORE! ★★★   ▤  ");
                if(file==0){ 
                    gotoxy(0,0); 
                    printf("FILE ERROR: SYSTEM CANNOT WRITE BEST SCORE ON \"SCORE.DAT\"");
                }
                else{
                    fprintf(file,"%d", score);
                    fclose(file);
                }
            }
            LinuxSleep(1000);
            while (kbhit()) getch();
            key=getch();
            reset();
        }
    }
}
 
void pause_game(void){ 
    int i,j;
    int x=5;
    int y=5;
    
    for(i=1;i<MAIN_X-2;i++){ 
        gotoxy(x,y+0); printf("▤▤▤▤▤▤▤▤▤▤▤▤▤▤▤▤▤");
        gotoxy(x,y+1); printf("▤                              ▤");
        gotoxy(x,y+2); printf("▤  +-----------------------+   ▤");
        gotoxy(x,y+3); printf("▤  |       P A U S E       |   ▤");
        gotoxy(x,y+4); printf("▤  +-----------------------+   ▤");
        gotoxy(x,y+5); printf("▤  Press any key to resume..   ▤");
        gotoxy(x,y+6); printf("▤                              ▤");
        gotoxy(x,y+7); printf("▤▤▤▤▤▤▤▤▤▤▤▤▤▤▤▤▤");
    }
    getch(); 
    
    printf("\033[H\033[J"); 
    reset_main_cpy();  
    draw_main();
    draw_map(); 
 
    for(i=1;i<3;i++){ 
        for(j=0;j<4;j++){
            if(blocks[b_type_next][0][i][j]==1) {
                gotoxy(MAIN_X+MAIN_X_ADJ+3+j,i+6);
                printf("■");
            }
            else{
                gotoxy(MAIN_X+MAIN_X_ADJ+3+j,i+6);
                printf("  ");
            }
        }
    }    
}
