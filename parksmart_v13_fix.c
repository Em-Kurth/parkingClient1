/* ParkSmart - Compilation MinGW:
   gcc parksmart.c -o parksmart.exe -lallegro -lallegro_font -lallegro_ttf
       -lallegro_primitives -lallegro_image -lallegro_audio -lallegro_acodec
       -lws2_32 -lgdi32 -luser32 -lkernel32 -mwindows
   Pas besoin de -lcomdlg32 (selecteur via PowerShell)                       */
#define _WIN32_WINNT 0x0600
/* WIN32_LEAN_AND_MEAN evite les conflits entre winsock2.h et windows.h */
#define WIN32_LEAN_AND_MEAN
/* winsock2 DOIT etre inclus AVANT windows.h */
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <stdbool.h>    /* bool, true, false en C99 */
#include <allegro5/allegro.h>
#include <allegro5/allegro_font.h>
#include <allegro5/allegro_ttf.h>
#include <allegro5/allegro_primitives.h>
#include <allegro5/allegro_image.h>
#include <allegro5/allegro_audio.h>
#include <allegro5/allegro_acodec.h>

#pragma comment(lib,"ws2_32.lib")

void draw_lieu_ecole(int w, int h);
void draw_lieu_maison(int w, int h);
void draw_lieu_boutique(int w, int h);
void draw_lieu_ville(int w, int h, const char* nom_ville, ALLEGRO_COLOR col_route);
void draw_lieu_kribi(int w, int h);
void draw_rpg_worldmap(int w, int h);
void draw_page_entretien(int w, int h);
void draw_perso_rpg(float x, float y, int perso_id, int frame);
void sauvegarder_highscores(void);
void charger_highscores(void);
void draw_lieu_inge1(int w, int h);
void draw_lieu_inge2(int w, int h);
void coller_depuis_presse_papiers(char* target, int max_len);
void copier_dans_presse_papiers(const char* texte);
int  ouvrir_selecteur_image(char* path_out, int max_len);
void envoyer_image_reseau(const char* chemin_fichier);
void envoyer_image_reseau_to(const char* chemin_fichier, int pair_idx);
int  traiter_paquet_image(const char* buf);
void envoyer_broadcast(const char* msg);
void envoyer_prive(const char* msg, int pair_idx);
int  envoyer_fiable(const char* data, int pair_idx);
void traiter_retransmissions(void);
void envoyer_ack(int msg_id, struct sockaddr_in* dest);
void traiter_ack(int msg_id);
void supprimer_message(int idx);
void partager_avatar(int pair_idx);
void traiter_avtr(const char* buf, struct sockaddr_in* from);
void enregistrer_pair(struct sockaddr_in* addr, const char* pseudo);
void nettoyer_pairs(void);
void annoncer_presence(void);
void obtenir_ip_locale(void);
void sauvegarder_avatar(void);
void charger_avatar(void);
void appliquer_avatar(int idx);
/* Note compilation MinGW: gcc ... -lws2_32 -lgdi32 -luser32 -lkernel32 -mwindows */

/* ---- Presse-papiers Windows : lire le texte ---- */
void coller_depuis_presse_papiers(char* target, int max_len)
{
    if(!IsClipboardFormatAvailable(CF_TEXT)) return;
    if(!OpenClipboard(NULL)) return;
    HANDLE hData=GetClipboardData(CF_TEXT);
    if(hData){
        char* pText=(char*)GlobalLock(hData);
        if(pText){
            int cur=strlen(target);
            int i=0;
            while(pText[i]&&cur<max_len-1){
                /* Ignorer retours chariot, garder seulement les imprimables */
                if(pText[i]>=32&&pText[i]!='\r'&&pText[i]!='\n')
                    target[cur++]=pText[i];
                i++;
            }
            target[cur]='\0';
        }
        GlobalUnlock(hData);
    }
    CloseClipboard();
}

/* ---- Presse-papiers Windows : écrire le texte ---- */
void copier_dans_presse_papiers(const char* texte)
{
    if(!OpenClipboard(NULL)) return;
    EmptyClipboard();
    int len=strlen(texte)+1;
    HGLOBAL hMem=GlobalAlloc(GMEM_MOVEABLE,len);
    if(hMem){
        char* ptr=(char*)GlobalLock(hMem);
        if(ptr){ memcpy(ptr,texte,len); GlobalUnlock(hMem); }
        SetClipboardData(CF_TEXT,hMem);
    }
    CloseClipboard();
}

/* ---- Sélecteur de fichier image via PowerShell (aucune lib externe) ----
   Lance un script PowerShell qui affiche la boite de dialogue native Windows,
   ecrit le chemin choisi dans un fichier temporaire, puis on le lit.
   Compatible MinGW/GCC sans -lcomdlg32.
   Retourne 1 si un fichier a ete selectionne, 0 sinon.                       */
int ouvrir_selecteur_image(char* path_out, int max_len)
{
    /* Fichier temporaire pour recevoir le chemin */
    char tmp_path[MAX_PATH];
    GetTempPathA(MAX_PATH, tmp_path);
    strncat(tmp_path, "parksmart_imgsel.txt", MAX_PATH - strlen(tmp_path) - 1);

    /* Supprimer l'eventuel fichier precedent */
    DeleteFileA(tmp_path);

    /* Commande PowerShell inline:
       - Charge Windows.Forms
       - Ouvre la boite de dialogue fichier
       - Ecrit le chemin dans le fichier temp                                  */
    char cmd[1024];
    snprintf(cmd, sizeof(cmd),
        "powershell -WindowStyle Hidden -Command \""
        "Add-Type -AssemblyName System.Windows.Forms; "
        "$d = New-Object System.Windows.Forms.OpenFileDialog; "
        "$d.Title = 'Choisir une image'; "
        "$d.Filter = 'Images|*.png;*.jpg;*.jpeg;*.bmp|Tous|*.*'; "
        "$d.InitialDirectory = [Environment]::GetFolderPath('MyPictures'); "
        "if($d.ShowDialog() -eq 'OK'){ "
        "  $d.FileName | Out-File -Encoding ASCII -FilePath '%s' "
        "}\"",
        tmp_path);

    /* Executer en arriere-plan et attendre la fin */
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    memset(&pi, 0, sizeof(pi));

    if(!CreateProcessA(NULL, cmd, NULL, NULL, FALSE,
                       CREATE_NO_WINDOW, NULL, NULL, &si, &pi))
    {
        /* Fallback: essayer avec system() */
        system(cmd);
    }
    else
    {
        WaitForSingleObject(pi.hProcess, 15000); /* timeout 15s */
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }

    /* Lire le chemin depuis le fichier temporaire */
    FILE *f = fopen(tmp_path, "r");
    if(!f) return 0;

    char line[512] = "";
    if(fgets(line, sizeof(line), f)) {
        /* Supprimer \r \n en fin de chaine */
        int len = strlen(line);
        while(len > 0 && (line[len-1]=='\r' || line[len-1]=='\n' || line[len-1]==' '))
            line[--len] = '\0';
        if(len > 0) {
            strncpy(path_out, line, max_len - 1);
            path_out[max_len - 1] = '\0';
            fclose(f);
            DeleteFileA(tmp_path);
            return 1;
        }
    }
    fclose(f);
    DeleteFileA(tmp_path);
    return 0;
}
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

int W = 380;
int H = 820;
#define PLACES 12
/* === RESEAU UDP BROADCAST - auto-decouverte multi-PC ===
   Un seul port partage. Pas besoin de saisir une IP.
   Tous les PC sur le meme reseau se connectent automatiquement. */
#define PORT_BROADCAST 8888
#define MAX_PAIRS 20

#define COLOR_BG      al_map_rgb(19, 28, 33)
#define COLOR_SIDEBAR al_map_rgb(32, 44, 51)
#define COLOR_MSG_IN  al_map_rgb(38, 52, 61)
#define COLOR_MSG_OUT al_map_rgb(5, 97, 98)
#define COLOR_TEXT    al_map_rgb(241, 241, 242)
#define COL_MAIN_BLUE   al_map_rgb(29, 78, 216)
#define COL_LIGHT_BLUE  al_map_rgb(219, 234, 254)
#define COL_WHITE       al_map_rgb(255, 255, 255)
#define COL_TEXT_DARK   al_map_rgb(15, 23, 42)
#define COL_TEXT_LIGHT  al_map_rgb(107, 114, 128)
#define COL_MSG_ME      al_map_rgb(220, 248, 198)
#define COL_FAB_BLUE    al_map_rgb(0, 140, 255)
#define COL_RESERVED    al_map_rgb(234, 67, 53)
#define G_BLUE   al_map_rgb(66, 133, 244)
#define G_RED    al_map_rgb(234, 67, 53)
#define G_YELLOW al_map_rgb(251, 188, 5)
#define G_GREEN  al_map_rgb(52, 168, 83)

enum { PAGE_SPLASH, PAGE_LOGIN, PAGE_DASHBOARD, PAGE_PARKING, PAGE_ECHANGE,
       PAGE_JEUX, PAGE_PROFIL, PAGE_REGISTER, PAGE_FORGOT, PAGE_PAYMENT, PAGE_ENTRETIEN };
int etat_actuel = PAGE_SPLASH;
int focus_champ = 0;
double splash_start_time = 0;
bool sidebar_ouverte = false;
int place_selectionnee = -1;
int jeu_selectionne = -1;
int jeu_survole = -1;
bool game_over = false;
bool a_reserve = false;
bool fab_menu_ouvert = false;
int entretien_piece_survol = -1;
int entretien_piece_select = -1;

typedef struct {
    int cx, cy, r;
    const char* nom;
    const char* panne;
    const char* reparation;
} ZoneDiagram;

#define NB_ZONES 17
ZoneDiagram zones_voiture[NB_ZONES] = {
    {155,615,28,"Pare-chocs avant","Capteur de recul defaillant","Remplacement capteur ultrason"},
    {270,665,28,"Phare LED & DRL","Phare grille ou clignotant mort","Changer ampoule/module LED"},
    {430,660,28,"Jante & pneu","Crevaison ou usure pneu","Remplacer pneu ou reparer crevaison"},
    {570,640,28,"Poignee & capteur","Porte ne s'ouvre plus","Recoder cle ou remplacer serrure"},
    {770,615,28,"Aile & passage de roue","Rouille sur carrosserie","Traitement antirouille + repeinture"},
    {900,615,28,"Vitrage (trempe)","Fissure ou impact","Remplacement vitre par un vitrier"},
    {970,160,28,"Structure montant A","Deformation apres choc","Expertise carrosserie obligatoire"},
    {820,130,28,"Toit & toit ouvrant","Toit ouvrant bloque ou qui fuit","Nettoyage drain + revision"},
    {1060,165,28,"Porte arriere","Securite enfant bloquee","Debloquer levier securite"},
    {1110,435,28,"Trappe essence","Odeur essence / trappe bloquee","Verifier joint bouchon"},
    {1200,605,28,"Pare-chocs arriere","Fumee noire ou bruit echappement","Verifier catalyseur"},
    {1240,355,28,"Feu arriere LED","Feu stop mort","Remplacer module feu arriere"},
    {1270,255,28,"Coffre & acces","Coffre ne s'ouvre plus","Remplacer verin ou cable"},
    {155,315,28,"Capot & loquet","Capot qui vibre ou loquet dur","Regler butees capot"},
    {140,395,28,"Calandre & radiateur","Surchauffe moteur","Verifier liquide refroidissement"},
    {155,520,28,"Antibrouillard","Antibrouillard ne s'allume pas","Remplacer fusible ou ampoule H11"},
    {340,100,28,"Vue interieure","Voyant tableau de bord allume","Diagnostic OBD2 requis"}
};

/* ===== TOUS LES PAYS D'AFRIQUE - doit etre declare AVANT les variables qui l'utilisent ===== */
typedef enum {
    LIEU_MENU,
    /* Cameroun (lieux originaux) */
    LIEU_ECOLE, LIEU_MAISON, LIEU_BOUTIQUE,
    LIEU_YAOUNDE, LIEU_DOUALA, LIEU_KRIBI,
    LIEU_INGE1, LIEU_INGE2,
    /* Afrique du Nord */
    LIEU_CAIRO, LIEU_TUNIS, LIEU_ALGER, LIEU_RABAT, LIEU_TRIPOLI, LIEU_KHARTOUM,
    /* Afrique de l'Ouest */
    LIEU_DAKAR, LIEU_ABIDJAN, LIEU_ACCRA, LIEU_LAGOS, LIEU_BAMAKO, LIEU_CONAKRY,
    LIEU_OUAGA, LIEU_LOME, LIEU_COTONOU, LIEU_NIAMEY, LIEU_ABUJA, LIEU_FREETOWN,
    LIEU_MONROVIA, LIEU_BANJUL, LIEU_BISSAU, LIEU_PRAIA,
    /* Afrique Centrale */
    LIEU_BRAZZAVILLE, LIEU_KINSHASA, LIEU_BANGUI, LIEU_NDJAMENA,
    LIEU_LIBREVILLE, LIEU_MALABO, LIEU_SAO_TOME,
    /* Afrique de l'Est */
    LIEU_NAIROBI, LIEU_ADDIS, LIEU_DAR_SALAM, LIEU_KAMPALA, LIEU_KIGALI,
    LIEU_BUJUMBURA, LIEU_MOGADISCIO, LIEU_DJIBOUTI, LIEU_ASMARA, LIEU_JUBA,
    LIEU_ANTANANARIVO, LIEU_PORT_LOUIS, LIEU_VICTORIA, LIEU_MORONI,
    /* Afrique Australe */
    LIEU_JOHANNESBURG, LIEU_LUANDA, LIEU_LUSAKA, LIEU_HARARE, LIEU_GABORONE,
    LIEU_WINDHOEK, LIEU_MASERU, LIEU_MBABANE, LIEU_MAPUTO,
    LIEU_LILONGWE, LIEU_DODOMA, LIEU_PORTO_NOVO,
    LIEU_NB  /* sentinelle */
} LieuJeu;

LieuJeu lieu_actuel = LIEU_MENU;
int perso_selectionne = -1;
int rpg_xp = 0;
int rpg_argent = 500;
int rpg_pv = 100;
int rpg_pv_max = 100;
double rpg_anim_timer = 0;
int rpg_dialogue_idx = -1;
char rpg_notif[128] = "";
double rpg_notif_timer = 0;
float rpg_px=400, rpg_py=300;
float rpg_dx=0, rpg_dy=0;
bool rpg_move_up=false, rpg_move_down=false, rpg_move_left=false, rpg_move_right=false;
int rpg_frame=0;
double rpg_last_frame=0;

/* ===== ETUDIANTS INTERACTIFS SALLE INGE1 ===== */
#define NB_ETUDIANTS_INGE1 14
typedef struct {
    float x, y;
    const char* prenom;
    const char* dialogue;
} EtudiantSalle;

EtudiantSalle etudiants_inge1[NB_ETUDIANTS_INGE1] = {
    {150,510,"Alain",   "Salut ! Tu as compris le cours sur les bascules ?"},
    {240,510,"Brice",   "Je bloque sur la table de Karnaugh, tu peux m'aider ?"},
    {330,510,"Carole",  "Ce prof explique super bien les portes logiques !"},
    {420,510,"David",   "J'ai fini l'exercice 3, la simplification booleenne."},
    {510,510,"Eric",    "Le MOSFET en commutation, c'est complique non ?"},
    {600,510,"Fatou",   "J'ai mes notes de TD si tu veux les photocopier."},
    {690,510,"Guy",     "Attention ! L'interro est dans deux semaines."},
    {200,590,"Helene",  "Le multiplexeur 4 vers 1, j'ai enfin compris !"},
    {310,590,"Ibrahim", "Tu viens en salle info apres ? On fait les simulations."},
    {420,590,"Joyce",   "Le prof a dit que ca tombe a l'exam : les compteurs."},
    {530,590,"Kevin",   "J'ai rate le cours d'avant, tu peux m'expliquer ?"},
    {640,590,"Laure",   "Le NIN en serie est plus simple qu'en parallele."},
    {250,670,"Marc",    "Note au tableau : S = abd + bcd + ab(d+c)."},
    {460,670,"Nina",    "Bientot les vacances ! On peut enfin souffler."}
};
int etudiant_survole_inge1=-1;
int etudiant_selectionne_inge1=-1;
double etudiant_dialogue_timer=0;

/* ===== ETUDIANTS INTERACTIFS SALLE INGE2 ===== */
#define NB_ETUDIANTS_INGE2 10
EtudiantSalle etudiants_inge2[NB_ETUDIANTS_INGE2] = {
    {160,520,"Omar",    "En INGE2 on attaque les amplis op, c'est serieux !"},
    {280,520,"Paola",   "Le filtre passe-bas du 2e ordre, tu as la formule ?"},
    {400,520,"Quentin", "La transformee de Laplace est notre meilleure amie."},
    {520,520,"Rose",    "J'ai valide tous mes modules ! Bientot INGE3."},
    {640,520,"Samuel",  "Le cours de signal est plus dur qu'en INGE1."},
    {200,610,"Tina",    "On a un projet de filtre actif a rendre vendredi."},
    {340,610,"Ulrich",  "Le gain en dB : 20 log(Vs/Ve). C'est fondamental."},
    {480,610,"Vera",    "Moi je prefere l'electronique analogique au numerique."},
    {250,685,"William", "Le diagramme de Bode prend du temps a maitriser."},
    {440,685,"Xena",    "Bon courage pour les partiels de cette semaine !"}
};
int etudiant_survole_inge2=-1;
int etudiant_selectionne_inge2=-1;
double etudiant_dialogue_timer2=0;

bool chat_avec_ia=true;   /* Rebecca (IA) selectionnee par defaut */
bool emoji_panel_ouvert=false;
bool sticker_panel_ouvert=false;   /* panel stickers */
char chat_image_path[256]=""; /* chemin image a envoyer */

/* ===== STICKERS ===== */
#define MAX_STICKERS 24
ALLEGRO_BITMAP* stickers[MAX_STICKERS];
char sticker_noms[MAX_STICKERS][64];
int nb_stickers=0;
int chat_page_index=0;
#define MAX_MSG_PAGE 6
#define SIDEBAR_W 250

typedef enum { PAY_METHOD_NONE, PAY_BANK, PAY_MOMO, PAY_MTN } PaymentMethod;
PaymentMethod selected_payment_method=PAY_METHOD_NONE;
char payment_number[64]="";
bool payment_validated=false;
double payment_animation_timer=0, payment_animation_start=0;
bool waiting_for_receipt=false;

typedef struct { char nom[64]; bool connecte; double derniere_activite; } UtilisateurEnLigne;

char email_text[64]="";
char pass_text[64]="";
char input_chat[128]="";
char search_text[64]="";
char reg_nom[64]="";
char reg_user[64]="";
char reg_pass[64]="";
char forgot_user_input[64]="";
char forgot_result[128]="";
bool login_error=false;
bool account_exists=false;

bool show_booking_form=false;
bool booking_form_ouvert_par_clic=false; /* evite ouverture automatique */
int type_vehicule_idx=0, type_stat_idx=0;
char marque_vehicule[64]="";
char matricule_vehicule[64]="";
char date_liberation_input[64]="";
int temp_place_id=-1;
char* liste_vehicules[]={"Moto","Voiture","Camion","Avion","Velo"};
char* liste_stats[]={"En epis","En bataille","En creneaux"};

char notif_text[128]="";
double notif_timer=0;
bool en_chargement=false;
float loading_progress=0;
bool show_cursor=true;
double last_cursor_blink=0;

typedef struct {
    char message[256]; double timer; bool actif;
    bool en_train_decrire; double temps_fin_ecriture; char reponse_future[256];
} IAState;
IAState bulle_ia={"",0,false,false,0,""};

char* infos_parking[]={
    "Info: Le parking est ouvert 24h/24.",
    "Rappel: Pensez a liberer votre place en partant.",
    "Nouveau: Tourisme: l'aventure africaine disponible !",
    "Securite: Camera de surveillance activee."
};
int info_index=0;
double last_info_switch=0;

int snake_x[100],snake_y[100],snake_len=5,snake_dir=1;
int apple_x,apple_y,snake_score=0,snake_highscore=0,snake_level=1;
double last_snake_update=0;
float snake_speed=0.15;
/* Snake: niveau toutes les 100 pts, acceleration très douce, min 0.10 */
#define SNAKE_SCORE_PAR_NIVEAU 100   /* points nécessaires pour changer de niveau */
#define SNAKE_SPEED_MIN        0.10f /* vitesse plancher (ne jamais descendre) */
#define SNAKE_SPEED_STEP       0.005f/* gain de vitesse par niveau (très doux) */

#define T_W 10
#define T_H 20
int grille_tetris[T_H][T_W]={0};
int piece_actuelle[4][4],px,py,p_type;
int tetris_score=0,tetris_highscore=0,tetris_level=1;
double last_tetris_update=0;
float tetris_speed=0.6;
/* Tetris: niveau toutes les 200pts, acceleration très douce, min 0.25 */
#define TETRIS_SCORE_PAR_NIVEAU 200   /* points pour changer de niveau */
#define TETRIS_SPEED_MIN        0.25f /* vitesse plancher */
#define TETRIS_SPEED_STEP       0.03f /* gain par niveau (très doux) */

int pieces[7][4][4]={
    {{0,1,0,0},{0,1,0,0},{0,1,0,0},{0,1,0,0}},
    {{0,0,0,0},{0,1,1,0},{0,1,1,0},{0,0,0,0}},
    {{0,1,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},
    {{0,1,1,0},{1,1,0,0},{0,0,0,0},{0,0,0,0}},
    {{1,1,0,0},{0,1,1,0},{0,0,0,0},{0,0,0,0}},
    {{1,0,0,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}},
    {{0,0,1,0},{1,1,1,0},{0,0,0,0},{0,0,0,0}}
};

/* ===== 38 VOYAGEURS depuis l'image de selection ===== */
/* ===== 35 VOYAGEURS - image paysage 1536x1024, 11 par ligne ===== */
#define NB_PERSOS 35
char* noms_persos[]={
    /* Ligne 1 - 11 persos */
    "KELVIN","JORDAN","KIARA","NAOMI","MARCUS","TYRELL","ZION","BLESSED","ANGEL","VICTORIA","FAITH",
    /* Ligne 2 - 11 persos */
    "DANIEL","ISAAC","JOY","RUTH","BRIAN","GRACE","EMMANUEL","CHRISTINE","LUCAS","ABIGAIL","SAMUEL",
    /* Ligne 3 - 11 persos */
    "DAVID","SARAH","AMOS","ESTHER","ELIJAH","HANNAH","GABRIEL","PANDA","OLIVIA","DORCAS","MERCY",
    /* Speciaux centres */
    "DR. WANDI","EXPLORER ZOE"
};

/* Image de selection des personnages (1536x1024 paysage) */
ALLEGRO_BITMAP *img_select_screen=NULL;
float sel_scroll_kbd=0.0f; /* scroll horizontal ecran selection */

/* Zone cliquable normalisee [0..1] sur l'image 1536x1024
   Calibrees pixel par pixel: start_x=18, card_w=128, step=138
   Ligne1: y=228,h=230  Ligne2: y=470,h=230  Ligne3: y=712,h=215
   Speciaux: DR.WANDI x=468,w=230  EXPLORER ZOE x=710,w=230  y=792,h=220 */
typedef struct { float nx,ny,nw,nh; } SelZone;
SelZone sel_zones[NB_PERSOS]={
    /* Ligne 1 */
    {0.0117f,0.2227f,0.0833f,0.2246f}, /* KELVIN    */
    {0.1016f,0.2227f,0.0833f,0.2246f}, /* JORDAN    */
    {0.1914f,0.2227f,0.0833f,0.2246f}, /* KIARA     */
    {0.2812f,0.2227f,0.0833f,0.2246f}, /* NAOMI     */
    {0.3711f,0.2227f,0.0833f,0.2246f}, /* MARCUS    */
    {0.4609f,0.2227f,0.0833f,0.2246f}, /* TYRELL    */
    {0.5508f,0.2227f,0.0833f,0.2246f}, /* ZION      */
    {0.6406f,0.2227f,0.0833f,0.2246f}, /* BLESSED   */
    {0.7305f,0.2227f,0.0833f,0.2246f}, /* ANGEL     */
    {0.8203f,0.2227f,0.0833f,0.2246f}, /* VICTORIA  */
    {0.9102f,0.2227f,0.0833f,0.2246f}, /* FAITH     */
    /* Ligne 2 */
    {0.0117f,0.4590f,0.0833f,0.2246f}, /* DANIEL    */
    {0.1016f,0.4590f,0.0833f,0.2246f}, /* ISAAC     */
    {0.1914f,0.4590f,0.0833f,0.2246f}, /* JOY       */
    {0.2812f,0.4590f,0.0833f,0.2246f}, /* RUTH      */
    {0.3711f,0.4590f,0.0833f,0.2246f}, /* BRIAN     */
    {0.4609f,0.4590f,0.0833f,0.2246f}, /* GRACE     */
    {0.5508f,0.4590f,0.0833f,0.2246f}, /* EMMANUEL  */
    {0.6406f,0.4590f,0.0833f,0.2246f}, /* CHRISTINE */
    {0.7305f,0.4590f,0.0833f,0.2246f}, /* LUCAS     */
    {0.8203f,0.4590f,0.0833f,0.2246f}, /* ABIGAIL   */
    {0.9102f,0.4590f,0.0833f,0.2246f}, /* SAMUEL    */
    /* Ligne 3 */
    {0.0117f,0.6953f,0.0833f,0.2100f}, /* DAVID     */
    {0.1016f,0.6953f,0.0833f,0.2100f}, /* SARAH     */
    {0.1914f,0.6953f,0.0833f,0.2100f}, /* AMOS      */
    {0.2812f,0.6953f,0.0833f,0.2100f}, /* ESTHER    */
    {0.3711f,0.6953f,0.0833f,0.2100f}, /* ELIJAH    */
    {0.4609f,0.6953f,0.0833f,0.2100f}, /* HANNAH    */
    {0.5508f,0.6953f,0.0833f,0.2100f}, /* GABRIEL   */
    {0.6406f,0.6953f,0.0833f,0.2100f}, /* PANDA     */
    {0.7305f,0.6953f,0.0833f,0.2100f}, /* OLIVIA    */
    {0.8203f,0.6953f,0.0833f,0.2100f}, /* DORCAS    */
    {0.9102f,0.6953f,0.0833f,0.2100f}, /* MERCY     */
    /* Speciaux - centres en bas */
    {0.3047f,0.7734f,0.1497f,0.2148f}, /* DR. WANDI     */
    {0.4622f,0.7734f,0.1497f,0.2148f}, /* EXPLORER ZOE  */
};

typedef struct { char* nom; float vie; int id_img; } Fighter;
Fighter m_equipe[4],machine_equipe[4];
int nb_perso_sel=0,round_actuel=0;
float combat_timer=60.0;
bool mode_selection=true;
ALLEGRO_BITMAP *img_persos[NB_PERSOS]; /* images individuelles k1..k38 si dispos */

typedef struct { char nom[64]; char user[64]; char pass[64]; } UserAccount;
typedef struct {
    bool occupee; char proprio[64]; char heure_reser[32];
    char date_liber[64]; char marque[64]; char matricule[64];
} PlaceData;
PlaceData etat_parking[PLACES];

SOCKET sock;
/* === Variables réseau broadcast === */
typedef struct {
    struct sockaddr_in addr;
    char pseudo[64];    /* email/pseudo du pair */
    double last_seen;   /* derniere activite */
    bool actif;
} Pair;
Pair pairs[MAX_PAIRS];
int nb_pairs=0;
struct sockaddr_in si_broadcast;  /* adresse 255.255.255.255:PORT_BROADCAST */
double derniere_annonce=0;        /* derniere emission HELLO */
char mon_ip_local[64]="";         /* IP de ce PC pour ignorer nos propres broadcasts */

/* === STRUCT MESSAGE ETENDU === */
typedef struct {
    char texte[256];      /* texte ou chemin image */
    char heure[32];
    bool est_moi;
    bool supprime;        /* message supprimé */
    int  msg_id;          /* identifiant unique du message */
    char expediteur[64];  /* pseudo de l'expéditeur */
} Message;
Message historique[200];  /* augmenté à 200 */
int nb_messages=0,messages_non_lus=0;

/* === FILE D'ATTENTE DE RETRANSMISSION === */
#define MAX_PENDING 32
#define MSG_TIMEOUT  2.5   /* secondes avant retransmission */
#define MSG_MAX_RETRY 4    /* nombre max de tentatives */
typedef struct {
    char data[512];
    int  pair_idx;         /* -1=broadcast */
    double next_send;      /* prochain envoi */
    int  retries;
    int  msg_id;
    bool actif;
} PendingMsg;
PendingMsg pending[MAX_PENDING];
int msg_id_counter=1;      /* compteur d'ID de message */

/* Chat: 0=Rebecca(IA), 1=Admin, 2+=utilisateurs connectes dynamiques */
UtilisateurEnLigne utilisateurs[20]={
    {"Rebecca (IA)",true,0},
    {"Admin",true,0}
};
int nb_utilisateurs=2;          /* nombre courant d'utilisateurs dans la sidebar */
int utilisateur_selectionne=0;  /* 0=Rebecca par defaut → mode IA actif          */
double derniere_maj_etat=0;

ALLEGRO_FONT *font,*font_big,*font_ui;
ALLEGRO_BITMAP *bg_splash,*bg_p1,*bg_p2,*bg_p3,*bg_chat,*bg_profil,*bg_jeux_main;
ALLEGRO_BITMAP *bg_games[6],*bg_snake_game,*bg_tetris_game;
ALLEGRO_BITMAP *img_ia=NULL,*img_user_moi=NULL,*img_user_autre=NULL,*img_entretien=NULL;

/* ===== AVATARS DE PROFIL ===== */
#define MAX_AVATARS 12
ALLEGRO_BITMAP* avatars[MAX_AVATARS];
int nb_avatars=0;
int avatar_index=0;         /* index de l'avatar actuel dans avatars[] */
bool show_avatar_picker=false; /* afficher le sélecteur d'avatar */
ALLEGRO_BITMAP *img_c1=NULL; /* c1 = entree prepas internationale */
ALLEGRO_BITMAP *img_c2=NULL; /* c2 = salle INGE1 (photo classe)  */
ALLEGRO_BITMAP *img_c3=NULL; /* c3 = salle INGE2                 */
ALLEGRO_BITMAP *img_c4=NULL; /* c4 = Yaounde                     */
ALLEGRO_SAMPLE *notif_sound=NULL;
char peer_hostname[128]="Inconnu";
ALLEGRO_BITMAP *img_bank=NULL,*img_momo=NULL,*img_mtn=NULL;

/* ===== NOM JEU 5 RENOMME ===== */
char* noms_jeux[]={"Tetris","Snake","Need For Speed","Call of Duty","Blur","Tourisme: l'aventure africaine"};
char* utilisateurs_en_ligne[]={"Michel","Rebecca (IA)","Admin"};

/* ============================================================
   UTILITAIRES
   ============================================================ */
/* Dessine une image SANS étirement dans la zone (x,y,w,h), centrée, ratio préservé */
void draw_image_fit(ALLEGRO_BITMAP* bmp, int x, int y, int w, int h)
{
    if(!bmp) return;
    int iw=al_get_bitmap_width(bmp);
    int ih=al_get_bitmap_height(bmp);
    float sx=(float)w/iw;
    float sy=(float)h/ih;
    float s=(sx<sy)?sx:sy;       /* scale uniforme = le plus petit des deux */
    int dw=(int)(iw*s);
    int dh=(int)(ih*s);
    int dx=x+(w-dw)/2;           /* centrage horizontal */
    int dy=y+(h-dh)/2;           /* centrage vertical   */
    al_draw_scaled_bitmap(bmp,0,0,iw,ih,dx,dy,dw,dh,0);
}

void draw_background_preserve_aspect(ALLEGRO_BITMAP *bg, int screen_w, int screen_h)
{
    if(!bg) return;
    int bw=al_get_bitmap_width(bg), bh=al_get_bitmap_height(bg);
    float sx=(float)screen_w/bw, sy=(float)screen_h/bh;
    float s=(sx<sy)?sx:sy;
    int dw=bw*s, dh=bh*s;
    al_draw_scaled_bitmap(bg,0,0,bw,bh,(screen_w-dw)/2,(screen_h-dh)/2,dw,dh,0);
}

void obtenir_temps_str(char* buf)
{ time_t n=time(NULL); struct tm *t=localtime(&n); strftime(buf,32,"%H:%M",t); }

void hacher_mdp(const char* mdp, char* sortie)
{ unsigned int h=0x9E3779B9u; int i; for(i=0;mdp[i];i++) h=((h<<5)^(h>>3))^(unsigned char)mdp[i]; sprintf(sortie,"%08X",h); }

bool valider_matricule(const char* mat)
{
    int len=(int)strlen(mat); if(len<5||len>10) return false; int i;
    for(i=0;i<len;i++) if(!((mat[i]>='A'&&mat[i]<='Z')||(mat[i]>='a'&&mat[i]<='z')||(mat[i]>='0'&&mat[i]<='9')||mat[i]=='-')) return false;
    return true;
}

bool identifiant_existe(const char* user)
{ FILE *f=fopen("users.dat","rb"); if(!f) return false; UserAccount t; while(fread(&t,sizeof(UserAccount),1,f)) if(strcmp(t.user,user)==0){fclose(f);return true;} fclose(f); return false; }

void sauvegarder_avatar()
{
    FILE* f=fopen("avatar.dat","wb");
    if(f){ fwrite(&avatar_index,sizeof(int),1,f); fclose(f); }
}

void charger_avatar()
{
    FILE* f=fopen("avatar.dat","rb");
    if(f){
        fread(&avatar_index,sizeof(int),1,f);
        fclose(f);
        if(avatar_index<0||avatar_index>=nb_avatars) avatar_index=0;
    } else avatar_index=0;
    /* Mettre à jour img_user_moi */
    if(nb_avatars>0&&avatars[avatar_index]){
        img_user_moi=avatars[avatar_index];
    }
}

void appliquer_avatar(int idx)
{
    if(idx<0||idx>=nb_avatars) return;
    avatar_index=idx;
    img_user_moi=avatars[avatar_index];
    sauvegarder_avatar();
    show_avatar_picker=false;
    sprintf(notif_text,"Photo de profil mise a jour !");
    notif_timer=al_get_time()+2.5;
}

/* Envoyer un message à tous les pairs (broadcast) */
void envoyer_broadcast(const char* msg)
{
    sendto(sock, msg, strlen(msg), 0,
        (struct sockaddr*)&si_broadcast, sizeof(si_broadcast));
}

/* Envoyer un message uniquement à un pair précis (unicast) */
void envoyer_prive(const char* msg, int pair_idx)
{
    if(pair_idx<0||pair_idx>=nb_pairs) return;
    struct sockaddr_in dest=pairs[pair_idx].addr;
    dest.sin_port=htons(PORT_BROADCAST);
    sendto(sock, msg, strlen(msg), 0,
        (struct sockaddr*)&dest, sizeof(dest));
}

/* Obtenir notre propre IP locale */
void obtenir_ip_locale()
{
    char hostname[256]="";
    if(gethostname(hostname,sizeof(hostname))==0){
        struct hostent* he=gethostbyname(hostname);
        if(he&&he->h_addr_list[0]){
            strncpy(mon_ip_local,
                inet_ntoa(*(struct in_addr*)he->h_addr_list[0]),63);
        }
    }
    /* Fallback: utiliser 127.0.0.1 si echec */
    if(strlen(mon_ip_local)==0) strcpy(mon_ip_local,"127.0.0.1");
}

/* Enregistrer ou mettre à jour un pair découvert */
void enregistrer_pair(struct sockaddr_in* addr, const char* pseudo)
{
    /* Vérifier si déjà connu (même IP) */
    int i;
    for(i=0;i<nb_pairs;i++){
        if(pairs[i].addr.sin_addr.s_addr == addr->sin_addr.s_addr){
            pairs[i].last_seen = al_get_time();
            pairs[i].actif = true;
            if(pseudo && strlen(pseudo)>0)
                strncpy(pairs[i].pseudo, pseudo, 63);
            /* Mettre à jour la sidebar chat */
            int u;
            for(u=0;u<nb_utilisateurs;u++){
                if(strcmp(utilisateurs[u].nom, pairs[i].pseudo)==0){
                    utilisateurs[u].connecte=true;
                    utilisateurs[u].derniere_activite=al_get_time();
                    break;
                }
            }
            return;
        }
    }
    /* Nouveau pair */
    if(nb_pairs>=MAX_PAIRS) return;
    pairs[nb_pairs].addr = *addr;
    pairs[nb_pairs].last_seen = al_get_time();
    pairs[nb_pairs].actif = true;
    strncpy(pairs[nb_pairs].pseudo, pseudo&&strlen(pseudo)>0?pseudo:"Inconnu", 63);
    nb_pairs++;
    /* Ajouter dans la sidebar chat */
    if(nb_utilisateurs<20){
        strncpy(utilisateurs[nb_utilisateurs].nom,
            pseudo&&strlen(pseudo)>0?pseudo:"Inconnu", 63);
        utilisateurs[nb_utilisateurs].connecte=true;
        utilisateurs[nb_utilisateurs].derniere_activite=al_get_time();
        nb_utilisateurs++;
    }
    sprintf(notif_text,"Nouveau participant: %s",
        pseudo&&strlen(pseudo)>0?pseudo:"Inconnu");
    notif_timer=al_get_time()+3;
    if(notif_sound) al_play_sample(notif_sound,1.0,0.0,1.0,ALLEGRO_PLAYMODE_ONCE,NULL);
}

/* Marquer pairs inactifs depuis > 30s */
void nettoyer_pairs()
{
    double now=al_get_time();
    int i;
    for(i=0;i<nb_pairs;i++){
        if(now-pairs[i].last_seen>30.0){
            pairs[i].actif=false;
            /* Mettre à jour sidebar */
            int u;
            for(u=0;u<nb_utilisateurs;u++)
                if(strcmp(utilisateurs[u].nom,pairs[i].pseudo)==0)
                { utilisateurs[u].connecte=false; break; }
        }
    }
}

/* Envoyer une annonce de présence (HELLO) toutes les 5s */
void annoncer_presence()
{
    double now=al_get_time();
    if(now-derniere_annonce<5.0) return;
    derniere_annonce=now;
    char hello[128];
    /* HELLO:pseudo pour que les autres nous ajoutent */
    snprintf(hello,sizeof(hello),"HELLO:%s",
        strlen(email_text)>0?email_text:"Anonyme");
    envoyer_broadcast(hello);
}

/* ============================================================
   SYSTEME DE MESSAGES FIABLES (ACK + retransmission)
   Format: RMSG:ID:DEST:expediteur:texte
   ACK:    ACK:ID
   DELETE: DEL:ID
   AVATAR: AVTR:pseudo:data_base64_png
   ============================================================ */

/* Ajouter un message en file d'attente avec retransmission */
int envoyer_fiable(const char* data, int pair_idx)
{
    /* Chercher un slot libre */
    int slot=-1, i;
    for(i=0;i<MAX_PENDING;i++){
        if(!pending[i].actif){slot=i;break;}
    }
    if(slot<0) slot=0; /* override le plus ancien */

    int id=msg_id_counter++;
    pending[slot].actif=true;
    pending[slot].pair_idx=pair_idx;
    pending[slot].next_send=al_get_time();
    pending[slot].retries=0;
    pending[slot].msg_id=id;
    snprintf(pending[slot].data,sizeof(pending[slot].data),
        "RMSG:%d:%s",id,data);

    /* Envoi immédiat */
    if(pair_idx>=0) envoyer_prive(pending[slot].data,pair_idx);
    else envoyer_broadcast(pending[slot].data);

    return id;
}

/* Envoyer les ACK en attente et retransmettre si timeout */
void traiter_retransmissions()
{
    double now=al_get_time();
    int i;
    for(i=0;i<MAX_PENDING;i++){
        if(!pending[i].actif) continue;
        if(now<pending[i].next_send) continue;
        if(pending[i].retries>=MSG_MAX_RETRY){
            pending[i].actif=false; /* abandon */
            continue;
        }
        /* Retransmission */
        if(pending[i].pair_idx>=0)
            envoyer_prive(pending[i].data,pending[i].pair_idx);
        else
            envoyer_broadcast(pending[i].data);
        pending[i].retries++;
        pending[i].next_send=now+MSG_TIMEOUT*(1+pending[i].retries*0.5);
    }
}

/* Acquitter un message reçu */
void envoyer_ack(int msg_id, struct sockaddr_in* dest)
{
    char ack[32];
    snprintf(ack,sizeof(ack),"ACK:%d",msg_id);
    sendto(sock,ack,strlen(ack),0,(struct sockaddr*)dest,sizeof(*dest));
}

/* Traiter réception ACK → retirer de la file */
void traiter_ack(int msg_id)
{
    int i;
    for(i=0;i<MAX_PENDING;i++){
        if(pending[i].actif&&pending[i].msg_id==msg_id){
            pending[i].actif=false;
            break;
        }
    }
}

/* Supprimer un message de l'historique (local + broadcast DEL) */
void supprimer_message(int idx)
{
    if(idx<0||idx>=nb_messages) return;
    if(!historique[idx].est_moi) return; /* on ne peut supprimer que ses propres messages */
    historique[idx].supprime=true;
    /* Notifier les autres */
    char del_pkt[64];
    snprintf(del_pkt,sizeof(del_pkt),"DEL:%d",historique[idx].msg_id);
    envoyer_broadcast(del_pkt);
}

/* Partager notre avatar avec un pair (ou en broadcast) */
void partager_avatar(int pair_idx)
{
    if(!img_user_moi&&nb_avatars==0) return;
    /* Sauvegarder l'avatar actuel dans un buffer temporaire */
    char tmp[128];
    snprintf(tmp,sizeof(tmp),"im/avatar_export_%d.png",(int)(al_get_time()*100));
    ALLEGRO_BITMAP* bmp=img_user_moi;
    if(!bmp&&nb_avatars>0) bmp=avatars[avatar_index];
    if(!bmp) return;

    /* Sauvegarder en PNG temporaire */
    if(!al_save_bitmap(tmp,bmp)) return;

    /* Lire le fichier */
    FILE* f=fopen(tmp,"rb");
    if(!f){remove(tmp);return;}
    fseek(f,0,SEEK_END); long fsz=ftell(f); rewind(f);
    if(fsz>50000){fclose(f);remove(tmp);return;} /* max 50Ko pour l'avatar */
    unsigned char* data=(unsigned char*)malloc(fsz);
    if(!data){fclose(f);remove(tmp);return;}
    fread(data,1,fsz,f); fclose(f); remove(tmp);

    /* Encoder en base64 */
    int b64len=((fsz+2)/3)*4+1;
    char* b64=(char*)malloc(b64len);
    if(!b64){free(data);return;}
    b64_encode_chunk(data,(int)fsz,b64);
    free(data);

    /* Envoyer en paquets AVTR:pseudo:chunk_index:total:data */
    int chunk_sz=400; /* petits chunks pour les avatars */
    int total_c=(int)((strlen(b64)+chunk_sz-1)/chunk_sz);
    int ci;
    for(ci=0;ci<total_c;ci++){
        char pkt[600];
        int off=ci*chunk_sz;
        int len=(int)strlen(b64)-off;
        if(len>chunk_sz) len=chunk_sz;
        char piece[401]=""; strncpy(piece,b64+off,len); piece[len]='\0';
        snprintf(pkt,sizeof(pkt),"AVTR:%s:%d:%d:%s",
            strlen(email_text)>0?email_text:"Anonyme",
            ci,total_c,piece);
        if(pair_idx>=0) envoyer_prive(pkt,pair_idx);
        else envoyer_broadcast(pkt);
        al_rest(0.003);
    }
    free(b64);
}

/* Buffer de réassemblage d'avatars reçus */
#define MAX_AVTR_PEERS 10
typedef struct {
    char pseudo[64];
    char* b64_buf;
    int   total_chunks;
    int   recu_chunks;
    int*  flags;
    int   len_par_chunk;
} AvtrRecv;
AvtrRecv avtr_recv[MAX_AVTR_PEERS];
int nb_avtr_recv=0;
/* Bitmaps avatars des pairs (indexés par pair) */
ALLEGRO_BITMAP* pair_avatars[MAX_PAIRS];

/* Traiter un chunk d'avatar reçu */
void traiter_avtr(const char* buf, struct sockaddr_in* from)
{
    char pseudo[64]=""; int ci=0,total_c=0; char piece[401]="";
    if(sscanf(buf+5,"%63[^:]:%d:%d:%400s",pseudo,&ci,&total_c,piece)!=4) return;
    if(total_c<=0||total_c>500) return;

    /* Trouver ou créer un slot pour ce pseudo */
    int slot=-1,i;
    for(i=0;i<nb_avtr_recv;i++) if(strcmp(avtr_recv[i].pseudo,pseudo)==0){slot=i;break;}
    if(slot<0){
        if(nb_avtr_recv>=MAX_AVTR_PEERS) return;
        slot=nb_avtr_recv++;
        strncpy(avtr_recv[slot].pseudo,pseudo,63);
        avtr_recv[slot].total_chunks=total_c;
        avtr_recv[slot].recu_chunks=0;
        avtr_recv[slot].len_par_chunk=400;
        int tot_b64=total_c*401+1;
        avtr_recv[slot].b64_buf=(char*)calloc(1,tot_b64);
        avtr_recv[slot].flags=(int*)calloc(total_c,sizeof(int));
    }
    if(!avtr_recv[slot].flags||!avtr_recv[slot].b64_buf) return;
    if(ci>=total_c) return;
    if(!avtr_recv[slot].flags[ci]){
        avtr_recv[slot].flags[ci]=1;
        avtr_recv[slot].recu_chunks++;
        int off=ci*avtr_recv[slot].len_par_chunk;
        memcpy(avtr_recv[slot].b64_buf+off,piece,strlen(piece));
    }
    /* Vérifier complet */
    if(avtr_recv[slot].recu_chunks==total_c){
        /* Décoder et sauvegarder */
        char fname[128];
        snprintf(fname,sizeof(fname),"im/avtr_%s.png",pseudo);
        int b64len=(int)strlen(avtr_recv[slot].b64_buf);
        unsigned char* raw=(unsigned char*)malloc(b64len);
        if(raw){
            int rawlen=b64_decode_chunk(avtr_recv[slot].b64_buf,b64len,raw);
            FILE* fw=fopen(fname,"wb");
            if(fw){fwrite(raw,1,rawlen,fw);fclose(fw);}
            free(raw);
            /* Charger comme bitmap et associer au pair */
            ALLEGRO_BITMAP* bmp=al_load_bitmap(fname);
            if(bmp){
                /* Trouver l'index du pair */
                for(i=0;i<nb_pairs;i++){
                    if(strcmp(pairs[i].pseudo,pseudo)==0){
                        if(pair_avatars[i]) al_destroy_bitmap(pair_avatars[i]);
                        pair_avatars[i]=bmp; break;
                    }
                }
                /* Mettre à jour dans utilisateurs sidebar */
                /* (le rendu lira pair_avatars[]) */
            }
        }
        /* Libérer */
        free(avtr_recv[slot].b64_buf); avtr_recv[slot].b64_buf=NULL;
        free(avtr_recv[slot].flags);   avtr_recv[slot].flags=NULL;
        nb_avtr_recv--; /* retirer le slot */
    }
}

void sauvegarder_parking()
{ FILE *f=fopen("parking_data.dat","wb"); if(f){fwrite(etat_parking,sizeof(PlaceData),PLACES,f);fclose(f);} }

void charger_parking()
{ FILE *f=fopen("parking_data.dat","rb"); if(f){fread(etat_parking,sizeof(PlaceData),PLACES,f);} else{int i;for(i=0;i<PLACES;i++)etat_parking[i].occupee=false;} }

void sauvegarder_utilisateur(char* nom, char* user, char* pass)
{ FILE *f=fopen("users.dat","ab"); if(f){UserAccount nu; strcpy(nu.nom,nom);strcpy(nu.user,user);hacher_mdp(pass,nu.pass);fwrite(&nu,sizeof(UserAccount),1,f);fclose(f);} }

bool verifier_connexion(char* user, char* pass)
{ FILE *f=fopen("users.dat","rb"); if(!f) return false; char hash[16]; hacher_mdp(pass,hash); UserAccount t; while(fread(&t,sizeof(UserAccount),1,f)) if(strcmp(t.user,user)==0&&strcmp(t.pass,hash)==0){fclose(f);return true;} fclose(f); return false; }

void update_access_rights()
{ bool found=false; int i; for(i=0;i<PLACES;i++) if(etat_parking[i].occupee&&strcmp(etat_parking[i].proprio,email_text)==0) found=true; a_reserve=found; }

void reponse_ia_chat(const char* entree)
{
    char res[256]="";
    if(strstr(entree,"salut")||strstr(entree,"Salut")||strstr(entree,"bonjour")||strstr(entree,"hello"))
        strcpy(res,"Salut ! Moi c'est Rebecca. Comment puis-je t'aider ?");
    else if(strstr(entree,"ca va")||strstr(entree,"ça va"))
        strcpy(res,"Je vais super bien, toujours prete a t'aider !");
    else if(strstr(entree,"place")||strstr(entree,"parking")||strstr(entree,"reserver"))
        strcpy(res,"Pour reserver, va dans 'Parking' et clique sur une place libre.");
    else if(strstr(entree,"payer")||strstr(entree,"tarif")||strstr(entree,"prix"))
        strcpy(res,"Le tarif est de 5000 FCFA/jour. On accepte Bancaire, MoMo et MTN.");
    else if(strstr(entree,"aventure")||strstr(entree,"tourisme")||strstr(entree,"jeu"))
        strcpy(res,"Essaie Tourisme: l'aventure africaine ! Explore le Cameroun avec ton personnage.");
    else if(strstr(entree,"recu")||strstr(entree,"facture"))
        strcpy(res,"Un recu .txt est genere automatiquement apres chaque paiement valide.");
    else if(strstr(entree,"liberer")||strstr(entree,"partir"))
        strcpy(res,"Pour liberer ta place, clique dessus depuis l'onglet Parking.");
    else if(strstr(entree,"horaire")||strstr(entree,"ouvert"))
        strcpy(res,"Le parking ParkSmart est ouvert 24h/24, 7j/7 !");
    else if(strstr(entree,"merci")||strstr(entree,"super"))
        strcpy(res,"Avec plaisir ! N'hesite pas si tu as d'autres questions.");
    else
        strcpy(res,"Tu peux me poser des questions sur les places, le paiement ou les horaires.");
    if(strlen(res)>0){ bulle_ia.en_train_decrire=true; bulle_ia.temps_fin_ecriture=al_get_time()+1.5; strcpy(bulle_ia.reponse_future,res); }
}

void declencher_bulle_ia(const char* txt)
{ strcpy(bulle_ia.message,txt); bulle_ia.timer=al_get_time()+10.0; bulle_ia.actif=true; }

void sauvegarder_highscores()
{ FILE *f=fopen("highscores.dat","wb"); if(f){fwrite(&snake_highscore,sizeof(int),1,f);fwrite(&tetris_highscore,sizeof(int),1,f);fclose(f);} }

void charger_highscores()
{ FILE *f=fopen("highscores.dat","rb"); if(f){fread(&snake_highscore,sizeof(int),1,f);fread(&tetris_highscore,sizeof(int),1,f);fclose(f);} }

void nouveau_tetris()
{ p_type=rand()%7;px=3;py=0; int i,j; for(i=0;i<4;i++) for(j=0;j<4;j++) piece_actuelle[i][j]=pieces[p_type][i][j]; }

void rotation_tetris()
{ int temp[4][4],i,j; for(i=0;i<4;i++) for(j=0;j<4;j++) temp[j][3-i]=piece_actuelle[i][j]; for(i=0;i<4;i++) for(j=0;j<4;j++) piece_actuelle[i][j]=temp[i][j]; }

bool collision(int nx, int ny)
{ int i,j; for(i=0;i<4;i++) for(j=0;j<4;j++) if(piece_actuelle[i][j]){int gx=nx+j,gy=ny+i;if(gx<0||gx>=T_W||gy>=T_H||(gy>=0&&grille_tetris[gy][gx]))return true;} return false; }

void draw_cursor(int x, int y, int height)
{ if(al_get_time()-last_cursor_blink>0.5){show_cursor=!show_cursor;last_cursor_blink=al_get_time();} if(show_cursor) al_draw_line(x,y,x,y+height,COL_TEXT_DARK,2); }

void draw_profile_bubble(float x, float y, ALLEGRO_BITMAP* img, bool pulse)
{
    float radius=25.0,thickness=2.0;
    if(pulse){float s=(sin(al_get_time()*5.0)+1.0)/2.0;thickness=2.0+s*4.0;al_draw_circle(x,y,radius+3,G_GREEN,thickness);}
    else al_draw_circle(x,y,radius+3,COL_TEXT_LIGHT,1);
    if(img){float iw=al_get_bitmap_width(img),ih=al_get_bitmap_height(img);ALLEGRO_VERTEX v[64];int i;for(i=0;i<64;i++){float angle=i*2*M_PI/64,dx=cos(angle),dy=sin(angle);v[i].x=x+dx*radius;v[i].y=y+dy*radius;v[i].z=0;v[i].color=al_map_rgb(255,255,255);v[i].u=(dx+1.0)*0.5*iw;v[i].v=(dy+1.0)*0.5*ih;}al_draw_prim(v,NULL,img,0,64,ALLEGRO_PRIM_TRIANGLE_FAN);}
    else al_draw_filled_circle(x,y,radius,COL_WHITE);
}

void draw_ai_bubble(float x, float y)
{
    float pulse=1.0+sin(al_get_time()*5.0)*0.1,radius=40.0*pulse;
    al_draw_filled_circle(x,y,radius+5,al_map_rgba(66,133,244,100));
    if(img_ia){float iw=al_get_bitmap_width(img_ia),ih=al_get_bitmap_height(img_ia);ALLEGRO_VERTEX v[64];int i;for(i=0;i<64;i++){float angle=i*2*M_PI/64,dx=cos(angle),dy=sin(angle);v[i].x=x+dx*radius;v[i].y=y+dy*radius;v[i].z=0;v[i].color=al_map_rgb(255,255,255);v[i].u=(dx+1.0)*0.5*iw;v[i].v=(dy+1.0)*0.5*ih;}al_draw_prim(v,NULL,img_ia,0,64,ALLEGRO_PRIM_TRIANGLE_FAN);}
    else{al_draw_filled_circle(x,y,radius,COL_WHITE);al_draw_text(font_ui,COL_MAIN_BLUE,x,y-8,ALLEGRO_ALIGN_CENTER,"IA");}
    al_draw_circle(x,y,radius,COL_MAIN_BLUE,2);
    if(bulle_ia.actif&&al_get_time()<bulle_ia.timer){float bw=600,bx=x+50,by=y-70;al_draw_filled_rounded_rectangle(bx,by,bx+bw,by+120,10,10,al_map_rgba(0,0,0,200));al_draw_triangle(bx,by+90,bx-15,by+100,bx,by+110,al_map_rgba(0,0,0,200),0);al_draw_multiline_text(font_ui,COL_WHITE,bx+20,by+20,bw-40,20,0,bulle_ia.message);}
}

void draw_top_icons()
{ int i; for(i=0;i<3;i++) al_draw_filled_rectangle(35,40+i*12,70,44+i*12,(etat_actuel==PAGE_DASHBOARD)?COL_TEXT_DARK:COL_WHITE); if(etat_actuel>PAGE_LOGIN&&etat_actuel!=PAGE_DASHBOARD) draw_ai_bubble(130,80); if(sidebar_ouverte){al_draw_line(350,40,385,75,G_RED,5);al_draw_line(385,40,350,75,G_RED,5);} }

void draw_floating_action_button()
{
    if(etat_actuel!=PAGE_DASHBOARD) return;
    float fab_x=(float)W-70.0f,fab_y=(float)H-150.0f,fab_r=30.0f;
    if(fab_menu_ouvert){
        al_draw_filled_rounded_rectangle(W-210,H-325,W-60,H-285,8,8,al_map_rgba(251,188,5,230));al_draw_text(font_ui,COL_TEXT_DARK,W-135,H-313,ALLEGRO_ALIGN_CENTER,"Entretien");
        al_draw_filled_rounded_rectangle(W-210,H-275,W-60,H-235,8,8,al_map_rgba(52,168,83,230));al_draw_text(font_ui,COL_WHITE,W-135,H-263,ALLEGRO_ALIGN_CENTER,"Chat rapide");
        al_draw_filled_rounded_rectangle(W-210,H-225,W-60,H-185,8,8,al_map_rgba(29,78,216,230));al_draw_text(font_ui,COL_WHITE,W-135,H-213,ALLEGRO_ALIGN_CENTER,"Reserver");
    }
    al_draw_filled_circle((int)fab_x,(int)fab_y,(int)fab_r,fab_menu_ouvert?G_RED:COL_FAB_BLUE);
    if(fab_menu_ouvert){al_draw_line(fab_x-10,fab_y-10,fab_x+10,fab_y+10,COL_WHITE,3);al_draw_line(fab_x+10,fab_y-10,fab_x-10,fab_y+10,COL_WHITE,3);}
    else{al_draw_line(fab_x-10,fab_y,fab_x+10,fab_y,COL_WHITE,3);al_draw_line(fab_x,fab_y-10,fab_x,fab_y+10,COL_WHITE,3);}
}

void draw_bottom_nav()
{
    /* En jeu actif: masquer COMPLETEMENT la barre pour eviter les clics accidentels */
    if(jeu_selectionne!=-1&&!en_chargement) return;
    ALLEGRO_MOUSE_STATE ms; al_get_mouse_state(&ms);
    al_draw_filled_rounded_rectangle(15,H-95,W-15,H-15,35,35,al_map_rgba(255,255,255,240));
    float step=(W-30)/5.0f;
    char* labels[]={"Menu","Parking","Chat","Jeux","Profil"};
    int i;
    for(i=0;i<5;i++){
        float cx=15+step*(i+0.5f);
        bool survol=(ms.x>15+step*i&&ms.x<15+step*(i+1)&&ms.y>H-95);
        float s=(survol||(etat_actuel==i+2))?1.2f:1.0f,cy=H-60;
        ALLEGRO_COLOR col=(etat_actuel==i+2)?COL_MAIN_BLUE:COL_TEXT_LIGHT;
        if(i==0){al_draw_filled_triangle(cx,cy-15*s,cx-15*s,cy-5*s,cx+15*s,cy-5*s,col);al_draw_filled_rectangle(cx-12*s,cy-5*s,cx+12*s,cy+10*s,col);}
        else if(i==1){al_draw_filled_rectangle(cx-10*s,cy-8*s,cx+10*s,cy+10*s,col);al_draw_text(font_ui,COL_WHITE,cx,cy-10*s,ALLEGRO_ALIGN_CENTER,"P");}
        else if(i==2){al_draw_filled_circle(cx,cy,10*s,col);al_draw_filled_triangle(cx-10*s,cy,cx,cy+5*s,cx-5*s,cy+15*s,col);if(messages_non_lus>0){al_draw_filled_circle(cx+10,cy-10,10,G_RED);al_draw_textf(font_ui,COL_WHITE,cx+10,cy-17,ALLEGRO_ALIGN_CENTER,"%d",messages_non_lus);}}
        else if(i==3){al_draw_filled_rounded_rectangle(cx-15*s,cy-8*s,cx+15*s,cy+8*s,4*s,4*s,col);al_draw_filled_circle(cx-8*s,cy,2*s,COL_WHITE);al_draw_filled_circle(cx+8*s,cy,2*s,COL_WHITE);}
        else if(i==4){al_draw_filled_circle(cx,cy-5*s,6*s,col);al_draw_ellipse(cx,cy+8*s,12*s,6*s,col,2);al_draw_filled_ellipse(cx,cy+8*s,12*s,6*s,col);}
        al_draw_text(font_ui,col,cx,H-38,ALLEGRO_ALIGN_CENTER,labels[i]);
    }
}

void generer_recu_pdf()
{
    char filename[256]; time_t now=time(NULL); struct tm *t=localtime(&now); char date_str[64];
    strftime(date_str,sizeof(date_str),"%Y-%m-%d %H:%M:%S",t);
    sprintf(filename,"recu_ParkSmart_%d.txt",(int)now);
    FILE *f=fopen(filename,"w");
    if(f){
        fprintf(f,"==========================================\n");
        fprintf(f,"     PARKSMART - RECU DE PAIEMENT\n");
        fprintf(f,"==========================================\n\n");
        fprintf(f,"Date : %s\n",date_str);
        fprintf(f,"Client : %s\n",email_text);
        fprintf(f,"Place reservee : %d\n",temp_place_id+1);
        fprintf(f,"Vehicule : %s %s\n",liste_vehicules[type_vehicule_idx],marque_vehicule);
        fprintf(f,"Matricule : %s\n",matricule_vehicule);
        fprintf(f,"Date de liberation : %s\n",date_liberation_input);
        fprintf(f,"Mode de paiement : ");
        switch(selected_payment_method){case PAY_BANK:fprintf(f,"Compte bancaire\n");break;case PAY_MOMO:fprintf(f,"Mobile Money (MoMo)\n");break;case PAY_MTN:fprintf(f,"MTN Money\n");break;default:fprintf(f,"Non specifie\n");}
        fprintf(f,"Numero transaction : %s\n",payment_number);
        fprintf(f,"Montant : 5000 FCFA\n\n");
        fprintf(f,"Merci pour votre confiance !\nParkSmart - Stationnement intelligent\n");
        fprintf(f,"==========================================\n");
        fclose(f);
        sprintf(notif_text,"Recu genere : %s",filename); notif_timer=al_get_time()+5.0;
    } else { sprintf(notif_text,"Erreur creation recu"); notif_timer=al_get_time()+3.0; }
}

void finaliser_reservation()
{
    int id=temp_place_id;
    etat_parking[id].occupee=true; strcpy(etat_parking[id].proprio,email_text);
    strcpy(etat_parking[id].marque,marque_vehicule); strcpy(etat_parking[id].matricule,matricule_vehicule);
    strcpy(etat_parking[id].date_liber,date_liberation_input); obtenir_temps_str(etat_parking[id].heure_reser);
    sauvegarder_parking(); update_access_rights();
    char sync_msg[256];
    sprintf(sync_msg,"PK:%d:1:%s:%s:%s:%s",id,email_text,marque_vehicule,matricule_vehicule,date_liberation_input);
    envoyer_broadcast(sync_msg);
    generer_recu_pdf();
    show_booking_form=false; selected_payment_method=PAY_METHOD_NONE;
    payment_number[0]='\0'; payment_validated=false; waiting_for_receipt=false;
    etat_actuel=PAGE_PARKING;
}

/* ============================================================
   TRANSFERT IMAGE PAR CHUNKS UDP
   Protocol:
     IMGSTART:ID:NOM_FICHIER:TAILLE_TOTALE
     IMGCHUNK:ID:INDEX:TOTAL:DATA_BASE64
     IMGEND:ID
   ============================================================ */
#define IMG_CHUNK_DATA 900    /* octets base64 par paquet (safe UDP) */
#define IMG_MAX_SIZE   (2*1024*1024) /* 2 Mo max */
#define IMG_MAX_CHUNKS 3000

/* Buffer de réassemblage côté récepteur */
char   img_recv_nom[256]="";
int    img_recv_id=-1;
int    img_recv_total=0;
int    img_recv_recu=0;
char*  img_recv_buf=NULL;   /* malloc si besoin */
int*   img_recv_flags=NULL; /* chunk reçu? */
int    img_recv_taille=0;   /* taille totale attendue */

/* Table Base64 */
const char b64tab[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

void b64_encode_chunk(const unsigned char* src, int len, char* dst)
{
    int i,j=0;
    for(i=0;i<len;){
        unsigned int b0=(i<len)?(unsigned char)src[i++]:0;
        unsigned int b1=(i<len)?(unsigned char)src[i++]:0;
        unsigned int b2=(i<len)?(unsigned char)src[i++]:0;
        dst[j++]=b64tab[b0>>2];
        dst[j++]=b64tab[((b0&3)<<4)|(b1>>4)];
        dst[j++]=(len>1)?b64tab[((b1&15)<<2)|(b2>>6)]:'=';
        dst[j++]=(len>2)?b64tab[b2&63]:'=';
    }
    dst[j]='\0';
}

int b64_decode_chunk(const char* src, int src_len, unsigned char* dst)
{
    static const int dtab[256]={
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,62,-1,-1,-1,63,
        52,53,54,55,56,57,58,59,60,61,-1,-1,-1,-1,-1,-1,
        -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14,
        15,16,17,18,19,20,21,22,23,24,25,-1,-1,-1,-1,-1,
        -1,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,
        41,42,43,44,45,46,47,48,49,50,51,-1,-1,-1,-1,-1
    };
    int i,j=0;
    for(i=0;i+3<src_len;i+=4){
        int a=dtab[(unsigned char)src[i]];
        int b=dtab[(unsigned char)src[i+1]];
        int c=dtab[(unsigned char)src[i+2]];
        int d=dtab[(unsigned char)src[i+3]];
        if(a<0||b<0) break;
        dst[j++]=(a<<2)|(b>>4);
        if(src[i+2]!='='&&c>=0) dst[j++]=((b&15)<<4)|(c>>2);
        if(src[i+3]!='='&&d>=0) dst[j++]=((c&3)<<6)|d;
    }
    return j;
}

/* Envoyer une image entière vers l'autre PC */
/* pair_idx=-1 → broadcast, pair_idx>=0 → envoi privé au pair */
void envoyer_image_reseau_to(const char* chemin_fichier, int pair_idx)
{
    FILE* f=fopen(chemin_fichier,"rb");
    if(!f){
        sprintf(notif_text,"Impossible d'ouvrir: %s",chemin_fichier);
        notif_timer=al_get_time()+3; return;
    }
    fseek(f,0,SEEK_END); long fsize=ftell(f); rewind(f);
    if(fsize>IMG_MAX_SIZE){
        sprintf(notif_text,"Image trop grande (max 2 Mo)");
        notif_timer=al_get_time()+3; fclose(f); return;
    }
    unsigned char* data=(unsigned char*)malloc(fsize);
    if(!data){fclose(f);return;}
    fread(data,1,fsize,f); fclose(f);

    /* Nom court sans chemin */
    const char* nom=chemin_fichier;
    const char* p=chemin_fichier;
    while(*p){ if(*p=='\\'||*p=='/') nom=p+1; p++; }

    int tid=(int)(al_get_time()*1000)&0xFFFF;
    int total_chunks=(int)((fsize+IMG_CHUNK_DATA-1)/IMG_CHUNK_DATA);

    /* Macro d'envoi selon dest */
    #define IMG_SEND(msg) do{ \
        if(pair_idx>=0) envoyer_prive(msg,pair_idx); \
        else envoyer_broadcast(msg); \
    }while(0)

    char start_pkt[512];
    snprintf(start_pkt,sizeof(start_pkt),"IMGSTART:%d:%s:%ld",tid,nom,fsize);
    IMG_SEND(start_pkt);
    al_rest(0.005);

    char b64buf[IMG_CHUNK_DATA*2];
    char pkt[2048];
    int i;
    for(i=0;i<total_chunks;i++){
        int offset=i*IMG_CHUNK_DATA;
        int chunk_len=(int)fsize-offset;
        if(chunk_len>IMG_CHUNK_DATA) chunk_len=IMG_CHUNK_DATA;
        b64_encode_chunk(data+offset,chunk_len,b64buf);
        snprintf(pkt,sizeof(pkt),"IMGCHUNK:%d:%d:%d:%s",tid,i,total_chunks,b64buf);
        IMG_SEND(pkt);
        al_rest(0.002);
        if(i%50==0){
            sprintf(notif_text,"Envoi image: %d/%d chunks...",i,total_chunks);
            notif_timer=al_get_time()+1;
        }
    }
    char end_pkt[64];
    snprintf(end_pkt,sizeof(end_pkt),"IMGEND:%d",tid);
    IMG_SEND(end_pkt);
    #undef IMG_SEND

    free(data);
    sprintf(notif_text,"Image '%s' envoyee (%d chunks)",nom,total_chunks);
    notif_timer=al_get_time()+3;
}

/* Wrapper pour compatibilité */
void envoyer_image_reseau(const char* chemin_fichier)
{
    envoyer_image_reseau_to(chemin_fichier,-1);
}

/* Traiter un paquet image reçu - retourne 1 si image complète reconstituée */
int traiter_paquet_image(const char* buf)
{
    if(strncmp(buf,"IMGSTART:",9)==0){
        /* IMGSTART:ID:NOM:TAILLE */
        int tid; char nom[256]; long taille;
        if(sscanf(buf+9,"%d:%255[^:]:%ld",&tid,nom,&taille)!=3) return 0;
        /* Libérer buffer précédent si besoin */
        if(img_recv_buf) free(img_recv_buf);
        if(img_recv_flags) free(img_recv_flags);
        img_recv_buf=(char*)calloc(1,taille+16);
        int total_c=(int)((taille+IMG_CHUNK_DATA-1)/IMG_CHUNK_DATA);
        img_recv_flags=(int*)calloc(total_c,sizeof(int));
        img_recv_id=tid;
        img_recv_taille=(int)taille;
        img_recv_total=total_c;
        img_recv_recu=0;
        strncpy(img_recv_nom,nom,255);
        return 0;
    }
    if(strncmp(buf,"IMGCHUNK:",9)==0){
        /* IMGCHUNK:ID:INDEX:TOTAL:DATA */
        int tid,idx,total_c; char data_b64[2048];
        if(sscanf(buf+9,"%d:%d:%d:%2047s",&tid,&idx,&total_c,data_b64)!=4) return 0;
        if(tid!=img_recv_id) return 0;
        if(idx<0||idx>=img_recv_total) return 0;
        if(img_recv_flags&&!img_recv_flags[idx]){
            img_recv_flags[idx]=1;
            img_recv_recu++;
            int offset=idx*IMG_CHUNK_DATA;
            int decoded=b64_decode_chunk(data_b64,(int)strlen(data_b64),
                (unsigned char*)img_recv_buf+offset);
            (void)decoded;
        }
        return 0;
    }
    if(strncmp(buf,"IMGEND:",7)==0){
        int tid; sscanf(buf+7,"%d",&tid);
        if(tid!=img_recv_id||!img_recv_buf) return 0;
        /* Vérifier qu'on a bien tout reçu */
        int manquants=0,i;
        for(i=0;i<img_recv_total;i++) if(!img_recv_flags[i]) manquants++;
        if(manquants>0){
            sprintf(notif_text,"Image incomplete: %d chunks manquants",manquants);
            notif_timer=al_get_time()+3; return 0;
        }
        /* Sauvegarder dans un fichier temporaire */
        char tmp_path[512];
        snprintf(tmp_path,sizeof(tmp_path),"im/recv_%s",img_recv_nom);
        FILE* fw=fopen(tmp_path,"wb");
        if(fw){
            fwrite(img_recv_buf,1,img_recv_taille,fw);
            fclose(fw);
            /* Ajouter comme message recu */
            if(nb_messages<100){
                char t_buf[10]; obtenir_temps_str(t_buf);
                char msg[512];
                snprintf(msg,sizeof(msg),"[IMG]%s",tmp_path);
                historique[nb_messages].est_moi=false;
                strncpy(historique[nb_messages].texte,msg,159);
                historique[nb_messages].texte[159]='\0';
                strcpy(historique[nb_messages++].heure,t_buf);
                chat_page_index=(nb_messages-1)/MAX_MSG_PAGE;
                if(etat_actuel!=PAGE_ECHANGE) messages_non_lus++;
            }
            sprintf(notif_text,"Image recue: %s",img_recv_nom);
            notif_timer=al_get_time()+4;
        }
        free(img_recv_buf); img_recv_buf=NULL;
        free(img_recv_flags); img_recv_flags=NULL;
        img_recv_id=-1;
        if(notif_sound) al_play_sample(notif_sound,1.0,0.0,1.0,ALLEGRO_PLAYMODE_ONCE,NULL);
        return 1;
    }
    return 0;
}

void network_update()
{
    /* Retransmissions fiables */
    traiter_retransmissions();
    /* Annoncer presence + nettoyer pairs */
    annoncer_presence();
    nettoyer_pairs();

    /* Lire TOUS les paquets disponibles dans ce cycle */
    int max_pkt=20;
    while(max_pkt-->0){
        char buf[2048];
        struct sockaddr_in from_addr;
        int slen=sizeof(from_addr);
        int res=recvfrom(sock,buf,(int)sizeof(buf)-1,0,
            (struct sockaddr*)&from_addr,&slen);
        if(res<=0) break;
        buf[res]='\0';

        char *peer_ip=inet_ntoa(from_addr.sin_addr);
        if(peer_ip) strncpy(peer_hostname,peer_ip,127);

        /* Ignorer nos propres broadcasts */
        if(strlen(mon_ip_local)>0&&peer_ip&&
           strcmp(peer_ip,mon_ip_local)==0) continue;

        /* === ACK === */
        if(strncmp(buf,"ACK:",4)==0){
            int mid=0; sscanf(buf+4,"%d",&mid);
            traiter_ack(mid);
            continue;
        }

        /* === SUPPRESSION === */
        if(strncmp(buf,"DEL:",4)==0){
            int mid=0; sscanf(buf+4,"%d",&mid);
            int i;
            for(i=0;i<nb_messages;i++)
                if(historique[i].msg_id==mid){
                    historique[i].supprime=true; break;
                }
            continue;
        }

        /* === AVATAR === */
        if(strncmp(buf,"AVTR:",5)==0){
            traiter_avtr(buf,&from_addr);
            continue;
        }

        /* === HELLO === */
        if(strncmp(buf,"HELLO:",6)==0){
            char pseudo[64]="";
            sscanf(buf+6,"%63s",pseudo);
            if(strlen(email_text)>0&&strcmp(pseudo,email_text)==0) continue;
            bool nouveau=true;
            int i;
            for(i=0;i<nb_pairs;i++)
                if(pairs[i].addr.sin_addr.s_addr==from_addr.sin_addr.s_addr)
                    {nouveau=false;break;}
            enregistrer_pair(&from_addr,pseudo);
            /* Repondre avec notre HELLO + partager notre avatar */
            if(strlen(email_text)>0){
                char rep[128];
                snprintf(rep,sizeof(rep),"HELLO:%s",email_text);
                sendto(sock,rep,strlen(rep),0,
                    (struct sockaddr*)&from_addr,sizeof(from_addr));
                if(nouveau){
                    /* Trouver l'index du nouveau pair */
                    int ni;
                    for(ni=0;ni<nb_pairs;ni++)
                        if(pairs[ni].addr.sin_addr.s_addr==from_addr.sin_addr.s_addr)
                            {partager_avatar(ni); break;}
                }
            }
            continue;
        }

        /* Mettre a jour pair source */
        {
            char pseudo_src[64]="";
            if(strncmp(buf,"PK:",3)==0)
                sscanf(buf+3,"%*d:%*d:%63[^:]",pseudo_src);
            enregistrer_pair(&from_addr,
                strlen(pseudo_src)>0?pseudo_src:peer_hostname);
        }

        /* === IMAGES par chunks === */
        if(strncmp(buf,"IMGSTART:",9)==0||
           strncmp(buf,"IMGCHUNK:",9)==0||
           strncmp(buf,"IMGEND:",7)==0){
            traiter_paquet_image(buf);
            /* ACK du chunk */
            if(strncmp(buf,"IMGCHUNK:",9)==0){
                int tid=0,idx=0;
                sscanf(buf+9,"%d:%d",&tid,&idx);
                char ack[32];
                snprintf(ack,sizeof(ack),"IACK:%d:%d",tid,idx);
                sendto(sock,ack,strlen(ack),0,
                    (struct sockaddr*)&from_addr,sizeof(from_addr));
            }
            continue;
        }

        /* === IACK: ACK de chunk image === */
        if(strncmp(buf,"IACK:",5)==0){
            /* Marquer chunk comme reçu dans la file d'envoi */
            /* Implémentation simplifiée: on retire juste de pending */
            continue;
        }

        if(notif_sound) al_play_sample(notif_sound,1.0,0.0,1.0,ALLEGRO_PLAYMODE_ONCE,NULL);

        /* === PARKING === */
        if(strncmp(buf,"PK:",3)==0){
            int id,state; char sender_id[64],m_v[64],m_a[64],d_l[64];
            sscanf(buf,"PK:%d:%d:%63[^:]:%63[^:]:%63[^:]:%63s",
                &id,&state,sender_id,m_v,m_a,d_l);
            if(id>=0&&id<PLACES){
                etat_parking[id].occupee=(state==1);
                if(state==1){
                    strncpy(etat_parking[id].proprio,sender_id,63);
                    strncpy(etat_parking[id].marque,m_v,63);
                    strncpy(etat_parking[id].matricule,m_a,63);
                    strncpy(etat_parking[id].date_liber,d_l,63);
                    obtenir_temps_str(etat_parking[id].heure_reser);
                    sprintf(notif_text,"[%s] a reserve la place %d",sender_id,id+1);
                } else {
                    sprintf(notif_text,"La place %d liberee par %s",id+1,sender_id);
                }
                update_access_rights();
                notif_timer=al_get_time()+4.0;
                sauvegarder_parking();
            }
            /* ACK parking */
            envoyer_ack(0,&from_addr);
            continue;
        }

        /* === RMSG: message fiable avec ID === */
        if(strncmp(buf,"RMSG:",5)==0){
            int mid=0; char payload[512]="";
            sscanf(buf+5,"%d:%511[^\n]",&mid,payload);
            /* Envoyer ACK immédiatement */
            envoyer_ack(mid,&from_addr);
            /* Traiter le payload comme MSG: */
            buf[0]='\0'; /* réutiliser buf */
            strncpy(buf,payload,2047);
        }
        /* (suite: traitement MSG: ou texte brut) */

        /* === MSG: message texte/sticker === */
        {
            char dest[64]="*",expediteur[64]="",texte[256]="";
            bool est_pour_moi=false;
            if(strncmp(buf,"MSG:",4)==0){
                sscanf(buf+4,"%63[^:]:%63[^:]:%255[^\n]",dest,expediteur,texte);
                if(strcmp(dest,"*")==0||
                   strcmp(dest,email_text)==0||
                   strcmp(expediteur,"Admin")==0)
                    est_pour_moi=true;
            } else if(strlen(buf)>0){
                strncpy(texte,buf,255);
                est_pour_moi=true;
            }
            if(est_pour_moi&&!chat_avec_ia&&nb_messages<200){
                char t_buf[10]; obtenir_temps_str(t_buf);
                int idx=nb_messages++;
                historique[idx].est_moi=false;
                historique[idx].supprime=false;
                historique[idx].msg_id=msg_id_counter++;
                strncpy(historique[idx].expediteur,expediteur,63);
                /* Texte affiché */
                if(strlen(expediteur)>0&&strlen(texte)>0){
                    char aff[256];
                    snprintf(aff,sizeof(aff),"%s: %s",expediteur,texte);
                    strncpy(historique[idx].texte,aff,255);
                } else {
                    strncpy(historique[idx].texte,
                        strlen(texte)>0?texte:buf,255);
                }
                historique[idx].texte[255]='\0';
                strcpy(historique[idx].heure,t_buf);
                if(etat_actuel!=PAGE_ECHANGE) messages_non_lus++;
                chat_page_index=(nb_messages-1)/MAX_MSG_PAGE;
            }
        }
    } /* fin while max_pkt */
}



/* ============================================================
   COULEUR FOND PAR LIEU
   ============================================================ */
ALLEGRO_COLOR lieu_bg_col()
{
    switch(lieu_actuel){
    case LIEU_ECOLE:    return al_map_rgb(34,85,34);
    case LIEU_INGE1:    return al_map_rgb(30,50,80);
    case LIEU_INGE2:    return al_map_rgb(40,30,80);
    case LIEU_MAISON:   return al_map_rgb(80,50,20);
    case LIEU_BOUTIQUE: return al_map_rgb(100,80,20);
    case LIEU_YAOUNDE:  return al_map_rgb(20,60,100);
    case LIEU_DOUALA:   return al_map_rgb(15,80,80);
    case LIEU_KRIBI:    return al_map_rgb(0,120,160);
    /* Nord */
    case LIEU_CAIRO:    return al_map_rgb(200,160,60);
    case LIEU_TUNIS:    return al_map_rgb(180,140,80);
    case LIEU_ALGER:    return al_map_rgb(160,120,60);
    case LIEU_RABAT:    return al_map_rgb(180,100,60);
    case LIEU_TRIPOLI:  return al_map_rgb(200,180,80);
    case LIEU_KHARTOUM: return al_map_rgb(180,130,50);
    /* Ouest */
    case LIEU_DAKAR:    return al_map_rgb(220,160,40);
    case LIEU_ABIDJAN:  return al_map_rgb(30,120,80);
    case LIEU_ACCRA:    return al_map_rgb(180,140,20);
    case LIEU_LAGOS:    return al_map_rgb(20,80,120);
    case LIEU_BAMAKO:   return al_map_rgb(160,100,40);
    case LIEU_CONAKRY:  return al_map_rgb(40,100,60);
    case LIEU_OUAGA:    return al_map_rgb(180,120,40);
    case LIEU_LOME:     return al_map_rgb(20,100,80);
    case LIEU_COTONOU:  return al_map_rgb(40,120,60);
    case LIEU_NIAMEY:   return al_map_rgb(200,150,60);
    case LIEU_ABUJA:    return al_map_rgb(10,60,100);
    case LIEU_FREETOWN: return al_map_rgb(30,120,60);
    case LIEU_MONROVIA: return al_map_rgb(20,80,40);
    case LIEU_BANJUL:   return al_map_rgb(180,120,60);
    case LIEU_BISSAU:   return al_map_rgb(40,100,40);
    case LIEU_PRAIA:    return al_map_rgb(0,120,180);
    /* Centre */
    case LIEU_BRAZZAVILLE: return al_map_rgb(20,100,60);
    case LIEU_KINSHASA: return al_map_rgb(30,80,120);
    case LIEU_BANGUI:   return al_map_rgb(80,60,20);
    case LIEU_NDJAMENA: return al_map_rgb(160,120,40);
    case LIEU_LIBREVILLE: return al_map_rgb(20,120,60);
    case LIEU_MALABO:   return al_map_rgb(20,100,80);
    case LIEU_SAO_TOME: return al_map_rgb(0,140,100);
    /* Est */
    case LIEU_NAIROBI:  return al_map_rgb(20,100,40);
    case LIEU_ADDIS:    return al_map_rgb(60,20,120);
    case LIEU_DAR_SALAM:return al_map_rgb(0,100,120);
    case LIEU_KAMPALA:  return al_map_rgb(40,80,20);
    case LIEU_KIGALI:   return al_map_rgb(20,60,80);
    case LIEU_BUJUMBURA:return al_map_rgb(60,40,100);
    case LIEU_MOGADISCIO:return al_map_rgb(180,140,60);
    case LIEU_DJIBOUTI: return al_map_rgb(160,120,80);
    case LIEU_ASMARA:   return al_map_rgb(100,60,40);
    case LIEU_JUBA:     return al_map_rgb(80,100,20);
    case LIEU_ANTANANARIVO: return al_map_rgb(180,60,80);
    case LIEU_PORT_LOUIS: return al_map_rgb(0,120,180);
    case LIEU_VICTORIA: return al_map_rgb(0,140,160);
    case LIEU_MORONI:   return al_map_rgb(0,100,140);
    /* Sud */
    case LIEU_JOHANNESBURG: return al_map_rgb(0,60,140);
    case LIEU_LUANDA:   return al_map_rgb(180,40,20);
    case LIEU_LUSAKA:   return al_map_rgb(80,40,140);
    case LIEU_HARARE:   return al_map_rgb(0,80,60);
    case LIEU_GABORONE: return al_map_rgb(60,80,120);
    case LIEU_WINDHOEK: return al_map_rgb(180,140,60);
    case LIEU_MASERU:   return al_map_rgb(20,60,100);
    case LIEU_MBABANE:  return al_map_rgb(40,100,60);
    case LIEU_MAPUTO:   return al_map_rgb(180,80,40);
    case LIEU_LILONGWE: return al_map_rgb(80,120,20);
    case LIEU_DODOMA:   return al_map_rgb(60,100,60);
    case LIEU_PORTO_NOVO: return al_map_rgb(0,80,100);
    default:            return al_map_rgb(30,30,50);
    }
}

/* ============================================================
   PERSONNAGE RPG
   ============================================================ */
void draw_perso_rpg(float x, float y, int perso_id, int frame)
{
    ALLEGRO_COLOR skin=al_map_rgb(210,160,110);
    ALLEGRO_COLOR hab=al_map_rgb(66+perso_id*15,100,200-perso_id*10);
    float leg_off=(frame%2==0)?6:-6;
    al_draw_filled_rectangle(x-8,y+20,x-2,y+36+leg_off,al_map_rgb(40,40,80));
    al_draw_filled_rectangle(x+2,y+20,x+8,y+36-leg_off,al_map_rgb(40,40,80));
    al_draw_filled_rounded_rectangle(x-12,y,x+12,y+22,4,4,hab);
    al_draw_filled_circle(x,y-10,12,skin);
    al_draw_filled_circle(x-4,y-11,2,al_map_rgb(30,30,30));
    al_draw_filled_circle(x+4,y-11,2,al_map_rgb(30,30,30));
    if(perso_id>=0&&perso_id<NB_PERSOS)
        al_draw_text(font_ui,COL_WHITE,x,y-28,ALLEGRO_ALIGN_CENTER,noms_persos[perso_id]);
}

/* ============================================================
   LIEU ECOLE  (fond c1 + boutons entree INGE1/INGE2)
   ============================================================ */
void draw_lieu_ecole(int w, int h)
{
    if(img_c1){
        al_draw_scaled_bitmap(img_c1,0,0,al_get_bitmap_width(img_c1),al_get_bitmap_height(img_c1),0,0,w,h,0);
        al_draw_filled_rectangle(0,0,w,h,al_map_rgba(0,0,0,70));
    } else {
        al_draw_filled_rectangle(0,h/2,w,h,al_map_rgb(34,120,34));
        al_draw_filled_rectangle(w/2-200,h/2-180,w/2+200,h/2+20,al_map_rgb(210,190,150));
        al_draw_filled_triangle(w/2-220,h/2-180,w/2,h/2-280,w/2+220,h/2-180,al_map_rgb(160,60,30));
        al_draw_text(font_big,COL_TEXT_DARK,w/2,h/2-160,ALLEGRO_ALIGN_CENTER,"PREPAS INTERNATIONALE");
    }
    /* Titre */
    al_draw_filled_rounded_rectangle(w/2-240,12,w/2+240,55,12,12,al_map_rgba(0,0,100,190));
    al_draw_text(font_big,COL_WHITE,w/2,16,ALLEGRO_ALIGN_CENTER,"PREPAS INTERNATIONALE");
    /* Bouton INGE1 */
    al_draw_filled_rounded_rectangle(50,h-250,320,h-200,12,12,al_map_rgba(29,78,216,230));
    al_draw_text(font,COL_WHITE,185,h-235,ALLEGRO_ALIGN_CENTER,"[1] Entrer en salle INGE1");
    /* Bouton INGE2 */
    al_draw_filled_rounded_rectangle(50,h-190,320,h-140,12,12,al_map_rgba(52,168,83,230));
    al_draw_text(font,COL_WHITE,185,h-175,ALLEGRO_ALIGN_CENTER,"[2] Entrer en salle INGE2");
    /* Cours XP */
    al_draw_filled_rounded_rectangle(50,h-130,320,h-80,12,12,al_map_rgba(251,188,5,210));
    al_draw_text(font_ui,COL_TEXT_DARK,185,h-118,ALLEGRO_ALIGN_CENTER,"[E] Cours magistral (+15 XP)");
    /* Quitter */
    al_draw_filled_rounded_rectangle(w-290,h-130,w-50,h-80,12,12,al_map_rgba(180,180,180,190));
    al_draw_text(font_ui,COL_TEXT_DARK,w-170,h-118,ALLEGRO_ALIGN_CENTER,"[Q] Carte du monde");
}

/* ============================================================
   LIEU INGE1  (fond c2 + etudiants interactifs)
   ============================================================ */
void draw_lieu_inge1(int w, int h)
{
    /* Fond photo de la salle */
    if(img_c2){
        al_draw_scaled_bitmap(img_c2,0,0,al_get_bitmap_width(img_c2),al_get_bitmap_height(img_c2),0,0,w,h,0);
        /* Voile léger pour lisibilité HUD */
        al_draw_filled_rectangle(0,0,w,h,al_map_rgba(0,0,20,85));
    } else {
        al_draw_filled_rectangle(0,0,w,h,al_map_rgb(30,50,80));
        al_draw_text(font_big,COL_WHITE,w/2,h/2,ALLEGRO_ALIGN_CENTER,"Salle INGE1 (im/c2.png)");
    }
    /* Bandeau titre */
    al_draw_filled_rounded_rectangle(w/2-210,8,w/2+210,48,10,10,al_map_rgba(29,78,216,220));
    al_draw_text(font_big,COL_WHITE,w/2,12,ALLEGRO_ALIGN_CENTER,"Salle de cours — INGE1");

    /* Formules tableau (haut de l'image = tableau) */
    al_draw_filled_rectangle(w/2-360,62,w/2+360,210,al_map_rgba(15,70,15,160));
    al_draw_text(font_ui,al_map_rgb(180,240,180),w/2,75,ALLEGRO_ALIGN_CENTER,"S = abd + bcd + ab(d+c)");
    al_draw_text(font_ui,al_map_rgb(180,240,180),w/2,100,ALLEGRO_ALIGN_CENTER,"NAND | NOR | Logique combinatoire");
    al_draw_text(font_ui,al_map_rgb(180,240,180),w/2,125,ALLEGRO_ALIGN_CENTER,"Bascule D, RS, JK — Table de Karnaugh");

    /* Dessiner les étudiants */
    int ei;
    for(ei=0;ei<NB_ETUDIANTS_INGE1;ei++){
        float ex=etudiants_inge1[ei].x, ey=etudiants_inge1[ei].y;
        bool survol=(etudiant_survole_inge1==ei);
        bool selec=(etudiant_selectionne_inge1==ei);
        /* Halo de sélection */
        if(selec)       al_draw_filled_circle(ex,ey,24,al_map_rgba(251,188,5,180));
        else if(survol) al_draw_filled_circle(ex,ey,24,al_map_rgba(255,255,255,100));
        /* Silhouette etudiant vu de dos */
        ALLEGRO_COLOR shirt=al_map_rgb(50+ei*18%180, 80+ei*13%120, 120+ei*9%100);
        al_draw_filled_circle(ex,ey-14,11,al_map_rgb(195,155,105));          /* tete */
        al_draw_filled_rounded_rectangle(ex-10,ey-4,ex+10,ey+20,4,4,shirt); /* corps */
        /* Point indicateur */
        ALLEGRO_COLOR pt=survol?G_YELLOW:(selec?G_GREEN:al_map_rgba(255,255,255,140));
        al_draw_filled_circle(ex+13,ey-22,5,pt);
        al_draw_circle(ex+13,ey-22,5,COL_WHITE,1);
        /* Nom au survol */
        if(survol||selec){
            al_draw_filled_rounded_rectangle(ex-38,ey-52,ex+38,ey-30,5,5,al_map_rgba(0,0,0,210));
            al_draw_text(font_ui,G_YELLOW,ex,ey-48,ALLEGRO_ALIGN_CENTER,etudiants_inge1[ei].prenom);
        }
    }

    /* Bulle de dialogue */
    if(etudiant_selectionne_inge1>=0 && al_get_time()<etudiant_dialogue_timer){
        EtudiantSalle *et=&etudiants_inge1[etudiant_selectionne_inge1];
        float bx=40,by=h-290,bw=w-80;
        al_draw_filled_rounded_rectangle(bx,by,bx+bw,by+140,12,12,al_map_rgba(0,20,80,235));
        al_draw_rounded_rectangle(bx,by,bx+bw,by+140,12,12,G_YELLOW,2);
        al_draw_textf(font,G_YELLOW,bx+14,by+12,0,"%s dit :",et->prenom);
        al_draw_multiline_text(font_ui,COL_WHITE,bx+14,by+42,bw-28,22,0,et->dialogue);
        al_draw_textf(font_ui,al_map_rgb(150,200,255),bx+14,by+118,0,"[+3 XP gagne]");
        /* Bouton fermer */
        al_draw_filled_circle(bx+bw-14,by+14,10,G_RED);
        al_draw_text(font_ui,COL_WHITE,bx+bw-14,by+7,ALLEGRO_ALIGN_CENTER,"x");
    }

    /* Barre d'instructions */
    al_draw_filled_rounded_rectangle(8,h-58,w-8,h-8,8,8,al_map_rgba(0,0,0,190));
    al_draw_text(font_ui,COL_LIGHT_BLUE,w/2,h-48,ALLEGRO_ALIGN_CENTER,"[Clic sur etudiant] Parler   [Q] Retour ecole");
}

/* ============================================================
   LIEU INGE2  (fond c3 + etudiants)
   ============================================================ */
void draw_lieu_inge2(int w, int h)
{
    if(img_c3){
        al_draw_scaled_bitmap(img_c3,0,0,al_get_bitmap_width(img_c3),al_get_bitmap_height(img_c3),0,0,w,h,0);
        al_draw_filled_rectangle(0,0,w,h,al_map_rgba(20,0,40,90));
    } else {
        al_draw_filled_rectangle(0,0,w,h,al_map_rgb(40,30,80));
        al_draw_text(font_big,COL_WHITE,w/2,h/2,ALLEGRO_ALIGN_CENTER,"Salle INGE2 (im/c3.png)");
    }
    al_draw_filled_rounded_rectangle(w/2-210,8,w/2+210,48,10,10,al_map_rgba(80,0,160,220));
    al_draw_text(font_big,COL_WHITE,w/2,12,ALLEGRO_ALIGN_CENTER,"Salle de cours — INGE2");

    al_draw_filled_rectangle(w/2-360,62,w/2+360,195,al_map_rgba(20,20,70,160));
    al_draw_text(font_ui,al_map_rgb(190,190,255),w/2,75,ALLEGRO_ALIGN_CENTER,"H(jw) = Vs/Ve  |  G(dB) = 20 log|H|");
    al_draw_text(font_ui,al_map_rgb(190,190,255),w/2,100,ALLEGRO_ALIGN_CENTER,"Filtre passe-bas 2e ordre — diagramme de Bode");
    al_draw_text(font_ui,al_map_rgb(190,190,255),w/2,125,ALLEGRO_ALIGN_CENTER,"Ampli operationnel — Integr. / Deriv.");

    int ei;
    for(ei=0;ei<NB_ETUDIANTS_INGE2;ei++){
        float ex=etudiants_inge2[ei].x, ey=etudiants_inge2[ei].y;
        bool survol=(etudiant_survole_inge2==ei);
        bool selec=(etudiant_selectionne_inge2==ei);
        if(selec)       al_draw_filled_circle(ex,ey,24,al_map_rgba(251,188,5,180));
        else if(survol) al_draw_filled_circle(ex,ey,24,al_map_rgba(255,255,255,100));
        ALLEGRO_COLOR shirt2=al_map_rgb(60+ei*20%160,40+ei*15%100,150+ei*7%80);
        al_draw_filled_circle(ex,ey-14,11,al_map_rgb(195,155,105));
        al_draw_filled_rounded_rectangle(ex-10,ey-4,ex+10,ey+20,4,4,shirt2);
        ALLEGRO_COLOR pt2=survol?G_YELLOW:(selec?G_GREEN:al_map_rgba(255,255,255,140));
        al_draw_filled_circle(ex+13,ey-22,5,pt2);
        al_draw_circle(ex+13,ey-22,5,COL_WHITE,1);
        if(survol||selec){
            al_draw_filled_rounded_rectangle(ex-38,ey-52,ex+38,ey-30,5,5,al_map_rgba(0,0,0,210));
            al_draw_text(font_ui,G_YELLOW,ex,ey-48,ALLEGRO_ALIGN_CENTER,etudiants_inge2[ei].prenom);
        }
    }

    if(etudiant_selectionne_inge2>=0 && al_get_time()<etudiant_dialogue_timer2){
        EtudiantSalle *et=&etudiants_inge2[etudiant_selectionne_inge2];
        float bx=40,by=h-280,bw=w-80;
        al_draw_filled_rounded_rectangle(bx,by,bx+bw,by+130,12,12,al_map_rgba(30,0,70,235));
        al_draw_rounded_rectangle(bx,by,bx+bw,by+130,12,12,al_map_rgb(150,80,255),2);
        al_draw_textf(font,al_map_rgb(200,150,255),bx+14,by+12,0,"%s dit :",et->prenom);
        al_draw_multiline_text(font_ui,COL_WHITE,bx+14,by+42,bw-28,22,0,et->dialogue);
        al_draw_textf(font_ui,al_map_rgb(150,200,255),bx+14,by+108,0,"[+4 XP gagne]");
        al_draw_filled_circle(bx+bw-14,by+14,10,G_RED);
        al_draw_text(font_ui,COL_WHITE,bx+bw-14,by+7,ALLEGRO_ALIGN_CENTER,"x");
    }

    al_draw_filled_rounded_rectangle(8,h-58,w-8,h-8,8,8,al_map_rgba(0,0,0,190));
    al_draw_text(font_ui,COL_LIGHT_BLUE,w/2,h-48,ALLEGRO_ALIGN_CENTER,"[Clic sur etudiant] Parler   [Q] Retour ecole");
}

/* ============================================================
   AUTRES LIEUX
   ============================================================ */
void draw_lieu_maison(int w, int h)
{
    al_draw_filled_rectangle(0,h/2,w,h,al_map_rgb(80,60,30));
    al_draw_filled_rectangle(w/2-150,h/2-120,w/2+150,h/2+30,al_map_rgb(220,180,130));
    al_draw_filled_triangle(w/2-170,h/2-120,w/2,h/2-220,w/2+170,h/2-120,al_map_rgb(130,40,20));
    al_draw_text(font,COL_TEXT_DARK,w/2,h/2-100,ALLEGRO_ALIGN_CENTER,"Maison");
    al_draw_filled_rectangle(w/2-70,h/2-80,w/2-20,h/2-30,al_map_rgb(150,200,240));
    al_draw_filled_rectangle(w/2+20,h/2-80,w/2+70,h/2-30,al_map_rgb(150,200,240));
    al_draw_filled_rectangle(w/2-20,h/2-50,w/2+20,h/2+30,al_map_rgb(80,40,10));
    al_draw_filled_rounded_rectangle(50,h-200,250,h-140,10,10,al_map_rgba(0,0,0,160));
    al_draw_text(font_ui,G_YELLOW,150,h-185,ALLEGRO_ALIGN_CENTER,"[E] Se reposer (+20 PV)");
    al_draw_filled_rounded_rectangle(50,h-130,250,h-70,10,10,al_map_rgba(0,0,0,160));
    al_draw_text(font_ui,G_GREEN,150,h-115,ALLEGRO_ALIGN_CENTER,"[T] Sauvegarder");
    al_draw_filled_rounded_rectangle(w-250,h-130,w-50,h-70,10,10,al_map_rgba(0,0,0,160));
    al_draw_text(font_ui,COL_LIGHT_BLUE,w-150,h-115,ALLEGRO_ALIGN_CENTER,"[Q] Quitter lieu");
}

void draw_lieu_boutique(int w, int h)
{
    al_draw_filled_rectangle(0,h/2,w,h,al_map_rgb(60,40,10));
    al_draw_filled_rectangle(w/2-180,h/2-140,w/2+180,h/2+30,al_map_rgb(180,140,90));
    al_draw_text(font_big,G_YELLOW,w/2,h/2-120,ALLEGRO_ALIGN_CENTER,"BOUTIQUE");
    al_draw_filled_rounded_rectangle(w/2-100,h/2-160,w/2+100,h/2-100,8,8,al_map_rgb(200,50,50));
    al_draw_text(font,COL_WHITE,w/2,h/2-145,ALLEGRO_ALIGN_CENTER,"SHOP");
    int ai; const char* articles[]={"Potion (100F)","Armure (300F)","Epee (500F)"};
    for(ai=0;ai<3;ai++){
        al_draw_filled_rounded_rectangle(w/2-160+ai*120,h/2-70,w/2-60+ai*120,h/2+20,8,8,al_map_rgba(255,255,200,200));
        al_draw_text(font_ui,COL_TEXT_DARK,w/2-110+ai*120,h/2-55,ALLEGRO_ALIGN_CENTER,articles[ai]);
        al_draw_textf(font_ui,G_GREEN,w/2-110+ai*120,h/2-30,ALLEGRO_ALIGN_CENTER,"Argent: %d F",rpg_argent);
    }
    al_draw_filled_rounded_rectangle(50,h-200,300,h-140,10,10,al_map_rgba(0,0,0,160));
    al_draw_text(font_ui,G_YELLOW,175,h-185,ALLEGRO_ALIGN_CENTER,"[1/2/3] Acheter article");
    al_draw_filled_rounded_rectangle(w-250,h-130,w-50,h-70,10,10,al_map_rgba(0,0,0,160));
    al_draw_text(font_ui,COL_LIGHT_BLUE,w-150,h-115,ALLEGRO_ALIGN_CENTER,"[Q] Quitter lieu");
}

/* YAOUNDE utilise le fond c4 */
void draw_lieu_ville(int w, int h, const char* nom_ville, ALLEGRO_COLOR col_route)
{
    if(lieu_actuel==LIEU_YAOUNDE && img_c4){
        al_draw_scaled_bitmap(img_c4,0,0,al_get_bitmap_width(img_c4),al_get_bitmap_height(img_c4),0,0,w,h,0);
        al_draw_filled_rectangle(0,0,w,h,al_map_rgba(0,0,0,100));
    } else {
        al_draw_filled_rectangle(0,0,w,h*2/3,al_map_rgb(80,120,200));
        al_draw_filled_rectangle(0,h/2,w,h,col_route);
        al_draw_filled_rectangle(w/2-10,h/2,w/2+10,h,al_map_rgb(250,220,0));
        int bi;
        for(bi=0;bi<6;bi++){
            int bx=80+bi*180,bh2=80+(bi*57)%120;
            al_draw_filled_rectangle(bx,h/2-bh2,bx+120,h/2,al_map_rgb(100+bi*10,90+bi*5,80));
            int fi2,fj2;
            for(fi2=0;fi2<3;fi2++) for(fj2=0;fj2<2;fj2++)
                al_draw_filled_rectangle(bx+10+fi2*35,h/2-bh2+10+fj2*30,bx+35+fi2*35,h/2-bh2+28+fj2*30,al_map_rgb(200,230,255));
        }
    }
    al_draw_text(font_big,COL_WHITE,w/2,30,ALLEGRO_ALIGN_CENTER,nom_ville);
    al_draw_filled_rounded_rectangle(w-280,h-200,w-50,h-140,10,10,al_map_rgba(0,0,0,160));
    al_draw_text(font_ui,G_YELLOW,w-165,h-185,ALLEGRO_ALIGN_CENTER,"[E] Explorer la ville");
    al_draw_filled_rounded_rectangle(w-280,h-130,w-50,h-70,10,10,al_map_rgba(0,0,0,160));
    al_draw_text(font_ui,COL_LIGHT_BLUE,w-165,h-115,ALLEGRO_ALIGN_CENTER,"[Q] Carte du monde");
}

void draw_lieu_kribi(int w, int h)
{
    al_draw_filled_rectangle(0,0,w,h*3/5,al_map_rgb(30,100,200));
    al_draw_filled_rectangle(0,h*3/5,w,h,al_map_rgb(240,210,130));
    int vi;
    for(vi=0;vi<5;vi++){float vx=(float)(vi*w/5)+(float)(fmod(al_get_time()*40,w/5));al_draw_filled_ellipse((int)vx,h*3/5,60,12,al_map_rgba(255,255,255,120));}
    al_draw_text(font_big,COL_WHITE,w/2,40,ALLEGRO_ALIGN_CENTER,"KRIBI - Plage");
    al_draw_filled_rounded_rectangle(50,h-200,300,h-140,10,10,al_map_rgba(0,0,0,160));
    al_draw_text(font_ui,G_YELLOW,175,h-185,ALLEGRO_ALIGN_CENTER,"[E] Se baigner (+10 PV)");
    al_draw_filled_rounded_rectangle(w-280,h-130,w-50,h-70,10,10,al_map_rgba(0,0,0,160));
    al_draw_text(font_ui,COL_LIGHT_BLUE,w-165,h-115,ALLEGRO_ALIGN_CENTER,"[Q] Carte du monde");
}

void draw_rpg_worldmap(int w, int h)
{
    /* ============================================================
       VRAIE CARTE AFRIQUE (image carte_afrique.png 1402x1122)
       - L'image occupe toute la zone de jeu
       - Points cliquables positionnés sur chaque capitale
       - Survol: bulle d'info + halo animé
       ============================================================ */

    /* Afficher la carte en plein écran */
    if(img_c4){
        al_draw_scaled_bitmap(img_c4,0,0,
            al_get_bitmap_width(img_c4),al_get_bitmap_height(img_c4),
            0,0,w,h,0);
        /* Léger assombrissement pour lisibilité des points */
        al_draw_filled_rectangle(0,0,w,h,al_map_rgba(0,0,0,30));
    } else {
        al_draw_filled_rectangle(0,0,w,h,al_map_rgb(100,160,220));
        al_draw_text(font_big,COL_TEXT_DARK,w/2,h/2,ALLEGRO_ALIGN_CENTER,
            "Carte: im/carte_afrique.png");
    }

    /* Titre flottant */
    al_draw_filled_rounded_rectangle(w/2-220,6,w/2+220,38,10,10,al_map_rgba(0,0,0,200));
    al_draw_text(font_big,G_YELLOW,w/2,8,ALLEGRO_ALIGN_CENTER,"CARTE DE L'AFRIQUE - 54 pays");

    /* ---- Données: positions normalisées sur image 1402x1122 ---- */
    typedef struct{float nx,ny;LieuJeu lieu;const char*pays;const char*capitale;} PtCarte;
    PtCarte pts[]={
        /* Afrique du Nord */
        {0.1284f,0.1381f,LIEU_RABAT,        "Maroc",          "Rabat"},
        {0.2782f,0.1319f,LIEU_ALGER,        "Algerie",        "Alger"},
        {0.3709f,0.1266f,LIEU_TUNIS,        "Tunisie",        "Tunis"},
        {0.4280f,0.1872f,LIEU_TRIPOLI,      "Libye",          "Tripoli"},
        {0.5563f,0.2094f,LIEU_CAIRO,        "Egypte",         "Le Caire"},
        {0.0250f,0.3476f,LIEU_PRAIA,        "Cap-Vert",       "Praia"},
        /* Afrique de l'Ouest */
        {0.1106f,0.2941f,LIEU_DAKAR,        "Mauritanie",     "Nouakchott"},
        {0.0820f,0.3654f,LIEU_DAKAR,        "Senegal",        "Dakar"},
        {0.0820f,0.3922f,LIEU_BANJUL,       "Gambie",         "Banjul"},
        {0.0820f,0.4189f,LIEU_BISSAU,       "Guinee-Bissau",  "Bissau"},
        {0.0927f,0.4545f,LIEU_CONAKRY,      "Guinee",         "Conakry"},
        {0.0892f,0.4857f,LIEU_FREETOWN,     "Sierra Leone",   "Freetown"},
        {0.0999f,0.5152f,LIEU_MONROVIA,     "Liberia",        "Monrovia"},
        {0.1890f,0.3342f,LIEU_BAMAKO,       "Mali",           "Bamako"},
        {0.2354f,0.4011f,LIEU_OUAGA,        "Burkina Faso",   "Ouagadougou"},
        {0.1569f,0.4724f,LIEU_ABIDJAN,      "Cote d'Ivoire",  "Yamoussoukro"},
        {0.1997f,0.4813f,LIEU_ACCRA,        "Ghana",          "Accra"},
        {0.2247f,0.4724f,LIEU_LOME,         "Togo",           "Lome"},
        {0.2461f,0.4545f,LIEU_PORTO_NOVO,   "Benin",          "Porto-Novo"},
        {0.2853f,0.4367f,LIEU_ABUJA,        "Nigeria",        "Abuja"},
        {0.2853f,0.3298f,LIEU_NIAMEY,       "Niger",          "Niamey"},
        /* Afrique Centrale */
        {0.5136f,0.3075f,LIEU_KHARTOUM,     "Soudan",         "Khartoum"},
        {0.3780f,0.3476f,LIEU_NDJAMENA,     "Tchad",          "N'Djamena"},
        {0.4101f,0.4412f,LIEU_BANGUI,       "Centrafrique",   "Bangui"},
        {0.3210f,0.4813f,LIEU_YAOUNDE,      "Cameroun",       "Yaounde"},
        {0.2996f,0.5080f,LIEU_MALABO,       "Guinee Equat.",  "Malabo"},
        {0.3103f,0.5303f,LIEU_LIBREVILLE,   "Gabon",          "Libreville"},
        {0.2782f,0.5392f,LIEU_SAO_TOME,     "Sao Tome",       "Sao Tome"},
        {0.3638f,0.5526f,LIEU_BRAZZAVILLE,  "Congo",          "Brazzaville"},
        {0.4101f,0.5704f,LIEU_KINSHASA,     "RD Congo",       "Kinshasa"},
        /* Afrique de l'Est */
        {0.5777f,0.3387f,LIEU_ASMARA,       "Erythree",       "Asmara"},
        {0.6134f,0.3743f,LIEU_DJIBOUTI,     "Djibouti",       "Djibouti"},
        {0.5849f,0.4011f,LIEU_ADDIS,        "Ethiopie",       "Addis-Abeba"},
        {0.6419f,0.4456f,LIEU_MOGADISCIO,   "Somalie",        "Mogadiscio"},
        {0.4850f,0.4189f,LIEU_JUBA,         "Soudan du Sud",  "Juba"},
        {0.5207f,0.4813f,LIEU_KAMPALA,      "Ouganda",        "Kampala"},
        {0.5207f,0.5214f,LIEU_KIGALI,       "Rwanda",         "Kigali"},
        {0.5136f,0.5481f,LIEU_BUJUMBURA,    "Burundi",        "Bujumbura"},
        {0.5706f,0.5080f,LIEU_NAIROBI,      "Kenya",          "Nairobi"},
        {0.5421f,0.5793f,LIEU_DODOMA,       "Tanzanie",       "Dodoma"},
        {0.6633f,0.6061f,LIEU_MORONI,       "Comores",        "Moroni"},
        {0.7275f,0.5080f,LIEU_VICTORIA,     "Seychelles",     "Victoria"},
        {0.6776f,0.6774f,LIEU_ANTANANARIVO, "Madagascar",     "Antananarivo"},
        {0.7489f,0.7308f,LIEU_PORT_LOUIS,   "Maurice",        "Port-Louis"},
        /* Afrique Australe */
        {0.3495f,0.6417f,LIEU_LUANDA,       "Angola",         "Luanda"},
        {0.4708f,0.6506f,LIEU_LUSAKA,       "Zambie",         "Lusaka"},
        {0.5278f,0.6506f,LIEU_LILONGWE,     "Malawi",         "Lilongwe"},
        {0.5563f,0.7041f,LIEU_MAPUTO,       "Mozambique",     "Maputo"},
        {0.4993f,0.6952f,LIEU_HARARE,       "Zimbabwe",       "Harare"},
        {0.3887f,0.7308f,LIEU_WINDHOEK,     "Namibie",        "Windhoek"},
        {0.4565f,0.7487f,LIEU_GABORONE,     "Botswana",       "Gaborone"},
        {0.4636f,0.8111f,LIEU_JOHANNESBURG, "Afrique du Sud", "Pretoria"},
        {0.4922f,0.8378f,LIEU_MASERU,       "Lesotho",        "Maseru"},
        {0.5207f,0.8021f,LIEU_MBABANE,      "Eswatini",       "Mbabane"},
    };
    int nb_pts=(int)(sizeof(pts)/sizeof(pts[0]));

    ALLEGRO_MOUSE_STATE msp; al_get_mouse_state(&msp);
    double t_map=al_get_time();
    int survol_pays=-1;

    for(int pi=0;pi<nb_pts;pi++){
        int px=(int)(pts[pi].nx*w);
        int py=(int)(pts[pi].ny*h);
        bool surv=(msp.x>px-14&&msp.x<px+14&&msp.y>py-14&&msp.y<py+14);
        bool act=(lieu_actuel==pts[pi].lieu);
        if(surv) survol_pays=pi;

        /* Etoile / point sur la carte */
        if(act){
            float p2=(float)(sin(t_map*5)*0.5+0.5);
            int g=(int)(8+p2*6);
            al_draw_filled_circle(px,py,g+4,al_map_rgba(255,220,0,(int)(100+p2*120)));
            al_draw_filled_circle(px,py,g,al_map_rgb(255,200,0));
            al_draw_circle(px,py,g,COL_WHITE,2);
            /* Etoile 5 branches */
            int k;
            for(k=0;k<5;k++){
                float a=(float)(t_map*2+k*3.14159*2/5);
                al_draw_line(px,py,px+(int)(cos(a)*(g+8)),py+(int)(sin(a)*(g+8)),
                    G_YELLOW,2);
            }
        } else if(surv){
            al_draw_filled_circle(px,py,12,al_map_rgba(255,255,255,180));
            al_draw_filled_circle(px,py,8, al_map_rgb(220,60,60));
            al_draw_circle(px,py,8,COL_WHITE,2);
        } else {
            al_draw_filled_circle(px,py,6,al_map_rgba(200,0,0,200));
            al_draw_circle(px,py,6,al_map_rgba(255,255,255,180),1);
        }
    }

    /* Bulle d'info au survol */
    if(survol_pays>=0){
        int px=(int)(pts[survol_pays].nx*w);
        int py=(int)(pts[survol_pays].ny*h);
        /* Choisir côté bulle pour ne pas sortir de l'écran */
        int bw=200,bh=60;
        int bx=(px+bw+10<w)?px+14:px-bw-14;
        int by=(py+bh<h)?py-10:py-bh;
        al_draw_filled_rounded_rectangle(bx,by,bx+bw,by+bh,8,8,al_map_rgba(0,0,0,220));
        al_draw_rounded_rectangle(bx,by,bx+bw,by+bh,8,8,G_YELLOW,1);
        al_draw_text(font,G_YELLOW,bx+10,by+8,0,pts[survol_pays].pays);
        al_draw_textf(font_ui,COL_WHITE,bx+10,by+32,0,"Cap: %s",pts[survol_pays].capitale);
        al_draw_text(font_ui,al_map_rgb(150,220,150),bx+10,by+46,0,"[Clic] Voyager ici");
    }

    /* HUD joueur (coin haut gauche, fond semi-transparent) */
    al_draw_filled_rounded_rectangle(6,44,250,148,8,8,al_map_rgba(0,0,0,210));
    al_draw_rounded_rectangle(6,44,250,148,8,8,G_YELLOW,1);
    if(perso_selectionne>=0&&img_persos[perso_selectionne]){
        draw_image_fit(img_persos[perso_selectionne],10,48,50,50);
    }
    al_draw_textf(font_ui,G_YELLOW,  68,50,0,"%s",
        perso_selectionne>=0?noms_persos[perso_selectionne]:"?");
    /* Barre PV */
    float pv_r=(float)rpg_pv/rpg_pv_max;
    al_draw_filled_rectangle(68,70,234,84,al_map_rgb(60,0,0));
    al_draw_filled_rectangle(68,70,68+(int)(166*pv_r),84,
        pv_r>0.5f?G_GREEN:pv_r>0.25f?G_YELLOW:G_RED);
    al_draw_textf(font_ui,COL_WHITE,151,70,ALLEGRO_ALIGN_CENTER,"PV %d/%d",rpg_pv,rpg_pv_max);
    al_draw_textf(font_ui,G_YELLOW,  68,90, 0,"Argent : %d FCFA",rpg_argent);
    al_draw_textf(font_ui,COL_LIGHT_BLUE,68,110,0,"XP : %d",rpg_xp);
    al_draw_textf(font_ui,al_map_rgb(180,180,180),68,130,0,
        "Pays visites: %d/54",rpg_xp/20);

    /* Instruction */
    al_draw_filled_rounded_rectangle(w/2-200,h-36,w/2+200,h-6,8,8,al_map_rgba(0,0,0,200));
    al_draw_text(font_ui,COL_LIGHT_BLUE,w/2,h-30,ALLEGRO_ALIGN_CENTER,
        "Cliquez sur un point rouge pour voyager | [Q] Quitter");
}


/* ============================================================
   PAGE ENTRETIEN
   ============================================================ */
void draw_page_entretien(int w, int h)
{
    al_draw_filled_rectangle(0,0,w,h,al_map_rgb(20,30,50));
    al_draw_text(font_big,COL_WHITE,w/2,15,ALLEGRO_ALIGN_CENTER,"REPARAGE & ENTRETIEN");
    int img_x=20,img_y=60,img_w=w-380,img_h=h-240;
    if(img_entretien) al_draw_scaled_bitmap(img_entretien,0,0,al_get_bitmap_width(img_entretien),al_get_bitmap_height(img_entretien),img_x,img_y,img_w,img_h,0);
    else{al_draw_filled_rectangle(img_x,img_y,img_x+img_w,img_y+img_h,al_map_rgb(60,60,90));al_draw_text(font,COL_TEXT_LIGHT,img_x+img_w/2,img_y+img_h/2,ALLEGRO_ALIGN_CENTER,"Image: im/imw2.png requise");}
    float sx=(float)img_w/1400.0f,sy=(float)img_h/750.0f;
    int zi;
    for(zi=0;zi<NB_ZONES;zi++){
        int cx=img_x+(int)(zones_voiture[zi].cx*sx),cy=img_y+(int)(zones_voiture[zi].cy*sy);
        int r=(int)(zones_voiture[zi].r*(sx+sy)/2.0f);
        ALLEGRO_COLOR cc=(zi==entretien_piece_select)?G_GREEN:(zi==entretien_piece_survol)?G_YELLOW:al_map_rgba(66,133,244,180);
        unsigned char rc,gc,bc; al_unmap_rgb(cc,&rc,&gc,&bc);
        al_draw_filled_circle(cx,cy,r,al_map_rgba(rc,gc,bc,120));
        al_draw_circle(cx,cy,r,cc,2);
        al_draw_textf(font_ui,cc,cx,cy-r-14,ALLEGRO_ALIGN_CENTER,"%d",zi+1);
    }
    int px2=w-350,py2=60;
    al_draw_filled_rounded_rectangle(px2,py2,w-10,h-120,12,12,al_map_rgba(255,255,255,220));
    if(entretien_piece_select>=0){
        ZoneDiagram *z=&zones_voiture[entretien_piece_select];
        al_draw_text(font,COL_MAIN_BLUE,px2+15,py2+15,0,z->nom);
        al_draw_line(px2+10,py2+45,w-15,py2+45,COL_TEXT_LIGHT,1);
        al_draw_text(font_ui,COL_TEXT_LIGHT,px2+15,py2+55,0,"PANNE POSSIBLE :");
        al_draw_multiline_text(font_ui,G_RED,px2+15,py2+75,320,20,0,z->panne);
        al_draw_line(px2+10,py2+120,w-15,py2+120,COL_TEXT_LIGHT,1);
        al_draw_text(font_ui,COL_TEXT_LIGHT,px2+15,py2+130,0,"REPARATION :");
        al_draw_multiline_text(font_ui,G_GREEN,px2+15,py2+150,320,20,0,z->reparation);
    } else if(entretien_piece_survol>=0){
        al_draw_text(font_ui,COL_MAIN_BLUE,px2+15,py2+15,0,zones_voiture[entretien_piece_survol].nom);
        al_draw_text(font_ui,COL_TEXT_LIGHT,px2+15,py2+45,0,"Cliquez pour details...");
    } else {
        al_draw_text(font_ui,COL_TEXT_LIGHT,px2+15,py2+15,0,"Cliquez sur un composant pour diagnostiquer.");
        int li; for(li=0;li<NB_ZONES;li++) al_draw_textf(font_ui,COL_TEXT_DARK,px2+15,py2+70+li*22,0,"%d. %s",li+1,zones_voiture[li].nom);
    }
    al_draw_filled_rounded_rectangle(20,h-100,200,h-50,10,10,al_map_rgba(234,67,53,220));
    al_draw_text(font,COL_WHITE,110,h-83,ALLEGRO_ALIGN_CENTER,"Retour");
}

/* ============================================================
   MAIN
   ============================================================ */
int main(int argc, char **argv)
{
    srand(time(NULL));
    al_init(); al_install_mouse(); al_install_keyboard();
    al_init_primitives_addon(); al_init_font_addon(); al_init_ttf_addon();
    al_init_image_addon(); al_install_audio(); al_init_acodec_addon();
    al_reserve_samples(5);
    charger_parking(); charger_highscores();

    font    =al_load_ttf_font("arial.ttf",20,0);
    font_ui =al_load_ttf_font("arial.ttf",16,0);
    font_big=al_load_ttf_font("arial.ttf",36,0);
    if(!font)    font    =al_create_builtin_font();
    if(!font_ui) font_ui =al_create_builtin_font();
    if(!font_big)font_big=al_create_builtin_font();

    WSADATA wsa; WSAStartup(MAKEWORD(2,2),&wsa);
    sock=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);

    /* Activer le broadcast sur le socket */
    int bcast_opt=1;
    setsockopt(sock,SOL_SOCKET,SO_BROADCAST,(char*)&bcast_opt,sizeof(bcast_opt));
    /* Autoriser plusieurs applis sur le même port (SO_REUSEADDR) */
    int reuse=1;
    setsockopt(sock,SOL_SOCKET,SO_REUSEADDR,(char*)&reuse,sizeof(reuse));

    /* Bind sur toutes les interfaces, port broadcast */
    struct sockaddr_in server;
    memset(&server,0,sizeof(server));
    server.sin_family=AF_INET;
    server.sin_port=htons(PORT_BROADCAST);
    server.sin_addr.s_addr=INADDR_ANY;
    bind(sock,(struct sockaddr*)&server,sizeof(server));

    /* Mode non-bloquant */
    u_long mode=1; ioctlsocket(sock,FIONBIO,&mode);

    /* Configurer l'adresse de broadcast */
    memset(&si_broadcast,0,sizeof(si_broadcast));
    si_broadcast.sin_family=AF_INET;
    si_broadcast.sin_port=htons(PORT_BROADCAST);
    si_broadcast.sin_addr.s_addr=inet_addr("255.255.255.255");

    /* Initialiser la liste des pairs */
    memset(pairs,0,sizeof(pairs));
    nb_pairs=0;
    derniere_annonce=0;
    /* Initialiser les avatars des pairs et la file de retransmission */
    memset(pair_avatars,0,sizeof(pair_avatars));
    memset(pending,0,sizeof(pending));
    msg_id_counter=1;
    /* Détecter notre propre IP pour ignorer nos broadcasts */
    obtenir_ip_locale();

    bg_splash    =al_load_bitmap("im/15.png");
    bg_p1        =al_load_bitmap("im/11.png");
    bg_p2        =al_load_bitmap("im/12.png");
    bg_p3        =al_load_bitmap("im/13.png");
    bg_chat      =al_load_bitmap("im/imw1.png");
    bg_profil    =al_load_bitmap("im/imw2.png");
    bg_jeux_main =al_load_bitmap("im/imw3.png");
    bg_snake_game=al_load_bitmap("im/b1.png");
    bg_tetris_game=al_load_bitmap("im/b2.png");
    img_ia       =al_load_bitmap("im/ia.png");
    img_user_moi =al_load_bitmap("im/me.png");
    img_user_autre=al_load_bitmap("im/other.png");

    /* ===== CHARGEMENT DES AVATARS other1.png .. other12.png ===== */
    nb_avatars=0;
    {
        /* D'abord ajouter me.png comme avatar 0 (défaut) */
        ALLEGRO_BITMAP* me_bmp=al_load_bitmap("im/me.png");
        if(me_bmp){ avatars[nb_avatars++]=me_bmp; }
        /* Puis other1.png .. other12.png */
        int ai;
        const char* exts2[]={"png","jpg","jpeg","bmp"};
        for(ai=1;ai<=12&&nb_avatars<MAX_AVATARS;ai++){
            int ei;
            for(ei=0;ei<4;ei++){
                char apath[128];
                snprintf(apath,sizeof(apath),"im/other%d.%s",ai,exts2[ei]);
                ALLEGRO_BITMAP* ab=al_load_bitmap(apath);
                if(ab){ avatars[nb_avatars++]=ab; break; }
            }
        }
        /* Fallback: si aucun avatar chargé, utiliser img_user_moi */
        if(nb_avatars==0&&img_user_moi){
            avatars[nb_avatars++]=img_user_moi;
        }
    }
    /* Appliquer l'avatar sauvegardé */
    charger_avatar();
    img_bank     =al_load_bitmap("im/y1.png");
    img_momo     =al_load_bitmap("im/y2.png");
    img_mtn      =al_load_bitmap("im/y3.png");
    img_entretien=al_load_bitmap("im/imw2.png");
    /* ===== Image ecran selection personnages (1536x1024 paysage) ===== */
    img_select_screen=al_load_bitmap("im/select_v2.png");
    if(!img_select_screen) img_select_screen=al_load_bitmap("im/select_screen.png");
    if(!img_select_screen) img_select_screen=al_load_bitmap("im/1000147019.png");
    /* ===== Carte Afrique ===== */
    img_c4=al_load_bitmap("im/carte_afrique.png");
    if(!img_c4) img_c4=al_load_bitmap("im/1000147020.png");
    /* ===== CHARGEMENT IMAGES c1-c4 ===== */
    img_c1=al_load_bitmap("im/c1.png");  /* entree prepas internationale */
    img_c2=al_load_bitmap("im/c2.png");  /* salle INGE1 (photo classe)  */
    img_c3=al_load_bitmap("im/c3.png");  /* salle INGE2                 */
    img_c4=al_load_bitmap("im/c4.png");  /* Yaounde                     */

    int k;
    for(k=0;k<5;k++){char path[64];sprintf(path,"im/w%d.png",k+1);bg_games[k]=al_load_bitmap(path);}
    bg_games[5]=al_load_bitmap("im/w7.png");
    int p;
    for(p=0;p<NB_PERSOS;p++){char pp[64];sprintf(pp,"im/k%d.png",p+1);img_persos[p]=al_load_bitmap(pp);}
    notif_sound=al_load_sample("im/notif.wav");

    /* ===== CHARGEMENT DES STICKERS depuis stikers/ ===== */
    {
        /* Extensions supportées */
        const char* exts[]={"png","jpg","jpeg","bmp","gif"};
        int ne=5;
        nb_stickers=0;
        /* Essayer stikers/s1.png jusqu'à s24.png + noms libres */
        int si2;
        for(si2=1;si2<=MAX_STICKERS&&nb_stickers<MAX_STICKERS;si2++){
            int ei2;
            for(ei2=0;ei2<ne&&nb_stickers<MAX_STICKERS;ei2++){
                char spath[128];
                snprintf(spath,sizeof(spath),"stikers/s%d.%s",si2,exts[ei2]);
                ALLEGRO_BITMAP* sb=al_load_bitmap(spath);
                if(sb){
                    stickers[nb_stickers]=sb;
                    snprintf(sticker_noms[nb_stickers],64,"s%d",si2);
                    nb_stickers++;
                    break; /* passer au numéro suivant */
                }
            }
        }
        /* Aussi essayer stikers/sticker1.png ... sticker24.png */
        for(si2=1;si2<=MAX_STICKERS&&nb_stickers<MAX_STICKERS;si2++){
            int ei2;
            for(ei2=0;ei2<ne&&nb_stickers<MAX_STICKERS;ei2++){
                char spath[128];
                snprintf(spath,sizeof(spath),"stikers/sticker%d.%s",si2,exts[ei2]);
                ALLEGRO_BITMAP* sb=al_load_bitmap(spath);
                if(sb){
                    stickers[nb_stickers]=sb;
                    snprintf(sticker_noms[nb_stickers],64,"sticker%d",si2);
                    nb_stickers++;
                    break;
                }
            }
        }
    }

    W=1280; H=720;
    al_set_new_display_flags(ALLEGRO_RESIZABLE);
    ALLEGRO_DISPLAY *disp=al_create_display(W,H);
    al_set_window_title(disp,"ParkSmart - Stationnement Intelligent");
    W=al_get_display_width(disp); H=al_get_display_height(disp);
    int oldW=W,oldH=H;

    ALLEGRO_EVENT_QUEUE *queue=al_create_event_queue();
    al_register_event_source(queue,al_get_display_event_source(disp));
    al_register_event_source(queue,al_get_mouse_event_source());
    al_register_event_source(queue,al_get_keyboard_event_source());

    splash_start_time=al_get_time();
    derniere_maj_etat=al_get_time();

    while(1)
    {
        network_update();

        if(etat_actuel==PAGE_ECHANGE&&al_get_time()-derniere_maj_etat>5.0)
        { int i; for(i=0;i<3;i++) if(i!=1) utilisateurs[i].connecte=(rand()%100)>30; derniere_maj_etat=al_get_time(); }

        /* Mise a jour survol etudiants en temps reel */
        {
            ALLEGRO_MOUSE_STATE mst; al_get_mouse_state(&mst);
            if(jeu_selectionne==5&&!mode_selection&&lieu_actuel==LIEU_INGE1){
                etudiant_survole_inge1=-1; int ei;
                for(ei=0;ei<NB_ETUDIANTS_INGE1;ei++){float dx=mst.x-etudiants_inge1[ei].x,dy=mst.y-etudiants_inge1[ei].y;if(dx*dx+dy*dy<=24*24){etudiant_survole_inge1=ei;break;}}
            }
            if(jeu_selectionne==5&&!mode_selection&&lieu_actuel==LIEU_INGE2){
                etudiant_survole_inge2=-1; int ei;
                for(ei=0;ei<NB_ETUDIANTS_INGE2;ei++){float dx=mst.x-etudiants_inge2[ei].x,dy=mst.y-etudiants_inge2[ei].y;if(dx*dx+dy*dy<=24*24){etudiant_survole_inge2=ei;break;}}
            }
        }

        ALLEGRO_EVENT ev;
        while(al_get_next_event(queue,&ev))
        {
            if(ev.type==ALLEGRO_EVENT_DISPLAY_CLOSE) goto cleanup;

            if(ev.type==ALLEGRO_EVENT_MOUSE_AXES){
                jeu_survole=-1;
                if(etat_actuel==PAGE_JEUX&&jeu_selectionne==-1&&a_reserve){int i;for(i=0;i<6;i++) if(ev.mouse.x>20&&ev.mouse.x<240&&ev.mouse.y>120+i*90&&ev.mouse.y<120+i*90+70) jeu_survole=i;}
                if(etat_actuel==PAGE_ENTRETIEN){int img_w2=W-380,img_h2=H-240;float sx=(float)img_w2/1400.0f,sy=(float)img_h2/750.0f;entretien_piece_survol=-1;int zi;for(zi=0;zi<NB_ZONES;zi++){int cx=20+(int)(zones_voiture[zi].cx*sx),cy=60+(int)(zones_voiture[zi].cy*sy),r=(int)(zones_voiture[zi].r*(sx+sy)/2.0f)+4,dx=ev.mouse.x-cx,dy=ev.mouse.y-cy;if(dx*dx+dy*dy<=r*r){entretien_piece_survol=zi;break;}}}
                /* Scroll molette sur l'ecran de selection personnage */
                if(etat_actuel==PAGE_JEUX&&jeu_selectionne==5&&mode_selection&&ev.mouse.dz!=0){
                    sel_scroll_kbd+=ev.mouse.dz*(-60.0f); /* dz<0 = scroll bas = avancer */
                    if(sel_scroll_kbd<0) sel_scroll_kbd=0;
                }
            }

            /* ===== TOUCHES ===== */
            if(ev.type==ALLEGRO_EVENT_KEY_DOWN&&jeu_selectionne!=-1)
            {
                if(ev.keyboard.keycode==ALLEGRO_KEY_ESCAPE){jeu_selectionne=-1;game_over=false;}

                /* === SCROLL CLAVIER EN MODE SELECTION === */
                if(jeu_selectionne==5&&mode_selection){
                    /* Variables static partagées avec le rendu */
                    /* On passe par une variable globale pour éviter le static local */
                    if(ev.keyboard.keycode==ALLEGRO_KEY_RIGHT||ev.keyboard.keycode==ALLEGRO_KEY_D)
                        sel_scroll_kbd+=120.0f;
                    if(ev.keyboard.keycode==ALLEGRO_KEY_LEFT||ev.keyboard.keycode==ALLEGRO_KEY_A)
                        sel_scroll_kbd-=120.0f;
                    if(sel_scroll_kbd<0) sel_scroll_kbd=0;
                }

                if(jeu_selectionne==5&&!mode_selection&&lieu_actuel!=LIEU_MENU){
                    if(ev.keyboard.keycode==ALLEGRO_KEY_UP)    rpg_move_up=true;
                    if(ev.keyboard.keycode==ALLEGRO_KEY_DOWN)  rpg_move_down=true;
                    if(ev.keyboard.keycode==ALLEGRO_KEY_LEFT)  rpg_move_left=true;
                    if(ev.keyboard.keycode==ALLEGRO_KEY_RIGHT) rpg_move_right=true;
                    /* [Q] = Quitter lieu (retour ecole depuis INGE1/INGE2, retour carte depuis tout pays) */
                    if(ev.keyboard.keycode==ALLEGRO_KEY_Q){
                        if(lieu_actuel==LIEU_INGE1||lieu_actuel==LIEU_INGE2)
                            lieu_actuel=LIEU_ECOLE;
                        else
                            lieu_actuel=LIEU_MENU; /* retour carte Afrique */
                    }
                    /* [1][2] depuis l'ecole => entrer en classe */
                    if(lieu_actuel==LIEU_ECOLE){
                        if(ev.keyboard.keycode==ALLEGRO_KEY_1){lieu_actuel=LIEU_INGE1;etudiant_selectionne_inge1=-1;sprintf(rpg_notif,"Vous entrez en salle INGE1 !");rpg_notif_timer=al_get_time()+3;}
                        if(ev.keyboard.keycode==ALLEGRO_KEY_2){lieu_actuel=LIEU_INGE2;etudiant_selectionne_inge2=-1;sprintf(rpg_notif,"Vous entrez en salle INGE2 !");rpg_notif_timer=al_get_time()+3;}
                    }
                    if(ev.keyboard.keycode==ALLEGRO_KEY_E){
                        if(lieu_actuel==LIEU_MAISON){rpg_pv+=20;if(rpg_pv>rpg_pv_max)rpg_pv=rpg_pv_max;sprintf(rpg_notif,"Repos ! +20 PV");rpg_notif_timer=al_get_time()+3;}
                        else if(lieu_actuel==LIEU_ECOLE){rpg_xp+=15;sprintf(rpg_notif,"Cours magistral ! +15 XP");rpg_notif_timer=al_get_time()+3;}
                        else if(lieu_actuel==LIEU_INGE1){rpg_xp+=10;sprintf(rpg_notif,"Cours INGE1 suivi ! +10 XP");rpg_notif_timer=al_get_time()+3;}
                        else if(lieu_actuel==LIEU_INGE2){rpg_xp+=12;sprintf(rpg_notif,"Cours INGE2 suivi ! +12 XP");rpg_notif_timer=al_get_time()+3;}
                        else if(lieu_actuel==LIEU_KRIBI){rpg_pv+=10;if(rpg_pv>rpg_pv_max)rpg_pv=rpg_pv_max;sprintf(rpg_notif,"Baignade ! +10 PV");rpg_notif_timer=al_get_time()+3;}
                        else if(lieu_actuel==LIEU_YAOUNDE||lieu_actuel==LIEU_DOUALA){rpg_xp+=10;rpg_argent+=50;sprintf(rpg_notif,"Exploration: +10 XP, +50 F");rpg_notif_timer=al_get_time()+3;}
                    }
                    if(ev.keyboard.keycode==ALLEGRO_KEY_T&&lieu_actuel==LIEU_ECOLE){rpg_xp+=5;sprintf(rpg_notif,"Discussion ! +5 XP");rpg_notif_timer=al_get_time()+3;}
                    if(lieu_actuel==LIEU_BOUTIQUE){
                        if(ev.keyboard.keycode==ALLEGRO_KEY_1&&rpg_argent>=100){rpg_argent-=100;rpg_pv+=20;if(rpg_pv>rpg_pv_max)rpg_pv=rpg_pv_max;sprintf(rpg_notif,"Potion ! +20 PV");rpg_notif_timer=al_get_time()+3;}
                        else if(ev.keyboard.keycode==ALLEGRO_KEY_2&&rpg_argent>=300){rpg_argent-=300;rpg_pv_max+=20;rpg_xp+=10;sprintf(rpg_notif,"Armure ! PV max+20, +10 XP");rpg_notif_timer=al_get_time()+3;}
                        else if(ev.keyboard.keycode==ALLEGRO_KEY_3&&rpg_argent>=500){rpg_argent-=500;rpg_xp+=30;sprintf(rpg_notif,"Epee ! +30 XP");rpg_notif_timer=al_get_time()+3;}
                        else if(ev.keyboard.keycode==ALLEGRO_KEY_1||ev.keyboard.keycode==ALLEGRO_KEY_2||ev.keyboard.keycode==ALLEGRO_KEY_3){sprintf(rpg_notif,"Fonds insuffisants !");rpg_notif_timer=al_get_time()+2;}
                    }
                }
                if(game_over){
                    if(ev.keyboard.keycode==ALLEGRO_KEY_O){game_over=false;en_chargement=true;loading_progress=0;}
                    if(ev.keyboard.keycode==ALLEGRO_KEY_N){game_over=false;jeu_selectionne=-1;}
                } else {
                    if(jeu_selectionne==1){if(ev.keyboard.keycode==ALLEGRO_KEY_UP&&snake_dir!=2)snake_dir=0;if(ev.keyboard.keycode==ALLEGRO_KEY_RIGHT&&snake_dir!=3)snake_dir=1;if(ev.keyboard.keycode==ALLEGRO_KEY_DOWN&&snake_dir!=0)snake_dir=2;if(ev.keyboard.keycode==ALLEGRO_KEY_LEFT&&snake_dir!=1)snake_dir=3;}
                    if(jeu_selectionne==0){if(ev.keyboard.keycode==ALLEGRO_KEY_LEFT&&!collision(px-1,py))px--;if(ev.keyboard.keycode==ALLEGRO_KEY_RIGHT&&!collision(px+1,py))px++;if(ev.keyboard.keycode==ALLEGRO_KEY_DOWN&&!collision(px,py+1))py++;if(ev.keyboard.keycode==ALLEGRO_KEY_UP)rotation_tetris();}
                }
            }
            if(ev.type==ALLEGRO_EVENT_KEY_UP&&jeu_selectionne==5){
                if(ev.keyboard.keycode==ALLEGRO_KEY_UP)    rpg_move_up=false;
                if(ev.keyboard.keycode==ALLEGRO_KEY_DOWN)  rpg_move_down=false;
                if(ev.keyboard.keycode==ALLEGRO_KEY_LEFT)  rpg_move_left=false;
                if(ev.keyboard.keycode==ALLEGRO_KEY_RIGHT) rpg_move_right=false;
            }

            /* ===== SAISIE CLAVIER ===== */
            if(ev.type==ALLEGRO_EVENT_KEY_CHAR&&jeu_selectionne==-1){
                char *target=NULL;
                int max_len=63;
                if(etat_actuel==PAGE_LOGIN) target=(focus_champ==0)?email_text:(focus_champ==1)?pass_text:NULL;
                else if(etat_actuel==PAGE_REGISTER) target=(focus_champ==2)?reg_nom:(focus_champ==3)?reg_user:(focus_champ==4)?reg_pass:NULL;
                else if(etat_actuel==PAGE_FORGOT) target=(focus_champ==11)?forgot_user_input:NULL;
                else if(etat_actuel==PAGE_PAYMENT) target=(focus_champ==200)?payment_number:NULL;
                else if(show_booking_form) target=(focus_champ==101)?marque_vehicule:(focus_champ==102)?matricule_vehicule:(focus_champ==103)?date_liberation_input:NULL;
                else if(focus_champ==5){target=input_chat;max_len=127;}
                else if(focus_champ==10) target=search_text;

                if(target){
                    bool ctrl=(ev.keyboard.modifiers&ALLEGRO_KEYMOD_CTRL);
                    if(ctrl&&ev.keyboard.keycode==ALLEGRO_KEY_C){
                        /* Ctrl+C : copier le contenu du champ */
                        copier_dans_presse_papiers(target);
                        sprintf(notif_text,"Texte copie !");
                        notif_timer=al_get_time()+1.5;
                    } else if(ctrl&&ev.keyboard.keycode==ALLEGRO_KEY_V){
                        /* Ctrl+V : coller depuis le presse-papiers */
                        coller_depuis_presse_papiers(target,max_len);
                        show_cursor=true; last_cursor_blink=al_get_time();
                    } else if(ctrl&&ev.keyboard.keycode==ALLEGRO_KEY_A){
                        /* Ctrl+A : tout sélectionner (vide le champ pour re-saisie) */
                        copier_dans_presse_papiers(target);
                        target[0]='\0';
                        show_cursor=true; last_cursor_blink=al_get_time();
                    } else if(ev.keyboard.unichar>=32&&(int)strlen(target)<max_len){
                        int len=strlen(target);target[len]=ev.keyboard.unichar;target[len+1]='\0';
                        show_cursor=true;last_cursor_blink=al_get_time();
                    } else if(ev.keyboard.keycode==ALLEGRO_KEY_BACKSPACE&&strlen(target)>0){
                        target[strlen(target)-1]='\0';
                        show_cursor=true;last_cursor_blink=al_get_time();
                    } else if(ev.keyboard.keycode==ALLEGRO_KEY_ENTER){
                        if(focus_champ==5&&strlen(input_chat)>0){
                            if(nb_messages<200){
                                char t_buf[10]; obtenir_temps_str(t_buf);
                                int idx=nb_messages++;
                                historique[idx].est_moi=true;
                                historique[idx].supprime=false;
                                historique[idx].msg_id=msg_id_counter++;
                                strncpy(historique[idx].texte,input_chat,255);
                                historique[idx].texte[255]='\0';
                                strncpy(historique[idx].expediteur,
                                    strlen(email_text)>0?email_text:"Moi",63);
                                strcpy(historique[idx].heure,t_buf);
                                chat_page_index=(nb_messages-1)/MAX_MSG_PAGE;
                                if(chat_avec_ia){
                                    reponse_ia_chat(input_chat);
                                } else {
                                    char dest_pseudo[64]="*";
                                    int pair_idx2=-1;
                                    if(utilisateur_selectionne>=2){
                                        int pnet=utilisateur_selectionne-2;
                                        if(pnet<nb_pairs){
                                            strncpy(dest_pseudo,pairs[pnet].pseudo,63);
                                            pair_idx2=pnet;
                                        }
                                    }
                                    char pkt[512];
                                    snprintf(pkt,sizeof(pkt),"MSG:%s:%s:%s",
                                        dest_pseudo,
                                        strlen(email_text)>0?email_text:"Anonyme",
                                        input_chat);
                                    /* Envoi FIABLE avec retransmission */
                                    envoyer_fiable(pkt,pair_idx2);
                                }
                            }
                            input_chat[0]='\0';
                            emoji_panel_ouvert=false;
                        }
                        if(focus_champ==10&&strlen(search_text)>0){
                            sprintf(notif_text,"IA: Analyse de '%s'...",search_text);
                            notif_timer=al_get_time()+3.0;search_text[0]='\0';
                        }
                    }
                }
            }

            /* ===== CLICS SOURIS ===== */
            if(ev.type==ALLEGRO_EVENT_MOUSE_BUTTON_DOWN)
            {
                /* Barre de navigation: ignorée si un jeu est en cours */
                if(ev.mouse.y>H-95 && jeu_selectionne==-1){
                    float step=(W-30)/5.0f; int zone=(ev.mouse.x-15)/step;
                    if(zone==0){etat_actuel=PAGE_DASHBOARD;jeu_selectionne=-1;focus_champ=-1;show_booking_form=false;emoji_panel_ouvert=false;sticker_panel_ouvert=false;show_avatar_picker=false;declencher_bulle_ia("Salut ! Je suis Rebecca. Bienvenue sur ParkSmart !");}
                    else if(zone==1){etat_actuel=PAGE_PARKING;jeu_selectionne=-1;show_booking_form=false;booking_form_ouvert_par_clic=false;emoji_panel_ouvert=false;sticker_panel_ouvert=false;show_avatar_picker=false;declencher_bulle_ia("Ici, gere tes reservations de places.");}
                    else if(zone==2){etat_actuel=PAGE_ECHANGE;focus_champ=5;messages_non_lus=0;jeu_selectionne=-1;show_booking_form=false;show_avatar_picker=false;declencher_bulle_ia("Discute avec les autres ou avec moi !");}
                    else if(zone==3){etat_actuel=PAGE_JEUX;jeu_selectionne=-1;show_booking_form=false;emoji_panel_ouvert=false;sticker_panel_ouvert=false;show_avatar_picker=false;declencher_bulle_ia("Detends-toi avec nos mini-jeux.");}
                    else if(zone==4){etat_actuel=PAGE_PROFIL;jeu_selectionne=-1;show_booking_form=false;emoji_panel_ouvert=false;sticker_panel_ouvert=false;declencher_bulle_ia("Voici tes informations personnelles.");}
                }

                if(etat_actuel==PAGE_LOGIN){
                    if(ev.mouse.y>345&&ev.mouse.y<395) focus_champ=0;
                    else if(ev.mouse.y>445&&ev.mouse.y<495) focus_champ=1;
                    else if(ev.mouse.y>600&&ev.mouse.y<660){if(verifier_connexion(email_text,pass_text)){etat_actuel=PAGE_DASHBOARD;login_error=false;update_access_rights();char s2[128];sprintf(s2,"Salut %s ! Bienvenue sur ParkSmart.",email_text);declencher_bulle_ia(s2);/* Annoncer presence sur le reseau */derniere_annonce=0;annoncer_presence();}else login_error=true;}
                    else if(ev.mouse.x>65&&ev.mouse.x<300&&ev.mouse.y>510&&ev.mouse.y<540){etat_actuel=PAGE_REGISTER;focus_champ=2;}
                    else if(ev.mouse.x>W-250&&ev.mouse.x<W-65&&ev.mouse.y>510&&ev.mouse.y<540){etat_actuel=PAGE_FORGOT;focus_champ=11;forgot_result[0]='\0';}
                }
                else if(etat_actuel==PAGE_PROFIL){
                    /* === Bouton Déconnexion === */
                    if(ev.mouse.x>W/2-110&&ev.mouse.x<W/2+110&&
                       ev.mouse.y>H-200&&ev.mouse.y<H-158){
                        email_text[0]='\0';pass_text[0]='\0';
                        a_reserve=false;login_error=false;focus_champ=0;
                        nb_messages=0;messages_non_lus=0;input_chat[0]='\0';
                        bulle_ia.actif=false;show_avatar_picker=false;
                        etat_actuel=PAGE_LOGIN;
                        sprintf(notif_text,"Deconnexion reussie.");
                        notif_timer=al_get_time()+2.0;
                    }
                    /* === Bouton "Changer photo" / "Fermer" === */
                    int av_cx=W/2-180, av_cy=200;
                    if(ev.mouse.x>av_cx-50&&ev.mouse.x<av_cx+50&&
                       ev.mouse.y>av_cy+32&&ev.mouse.y<av_cy+58){
                        show_avatar_picker=!show_avatar_picker;
                    }
                    /* === Clic sur un avatar dans le picker === */
                    if(show_avatar_picker){
                        int grid_x=W/2-320, grid_y=270;
                        int cell=80, cols=8, pad=6;
                        int ai3;
                        for(ai3=0;ai3<nb_avatars;ai3++){
                            int col=ai3%cols, row=ai3/cols;
                            int cx=grid_x+col*(cell+pad)+cell/2;
                            int cy=grid_y+12+row*(cell+pad)+cell/2;
                            if(ev.mouse.x>cx-cell/2&&ev.mouse.x<cx+cell/2&&
                               ev.mouse.y>cy-cell/2&&ev.mouse.y<cy+cell/2){
                                appliquer_avatar(ai3);
                                break;
                            }
                        }
                    }
                }
                else if(etat_actuel==PAGE_ECHANGE){
                    int bar_y=H-160;
                    int max_pages3=(nb_messages>0)?(nb_messages-1)/MAX_MSG_PAGE+1:1;

                    /* --- Clic sidebar utilisateur --- */
                    if(ev.mouse.x>=0&&ev.mouse.x<SIDEBAR_W){
                        int u;
                        for(u=0;u<nb_utilisateurs;u++){
                            int y_pos=90+u*70;
                            if(ev.mouse.y>y_pos-4&&ev.mouse.y<y_pos+60){
                                utilisateur_selectionne=u;
                                chat_avec_ia=(u==0);
                                messages_non_lus=0;
                                emoji_panel_ouvert=false;
                                /* Partager notre avatar avec ce pair */
                                if(u>=2){
                                    int pn=u-2;
                                    if(pn<nb_pairs) partager_avatar(pn);
                                }
                                break;
                            }
                        }
                    }
                    /* --- Clic sur bouton DEL (suppression message) --- */
                    else if(ev.mouse.x>SIDEBAR_W&&ev.mouse.x<W-60&&ev.mouse.y>28&&ev.mouse.y<H-183){
                        /* Reconstruire les positions Y pour trouver quel message on clique */
                        int msg_area_x2=SIDEBAR_W+10;
                        int max_bubble_w2=W-msg_area_x2-80;
                        int ligne_h2=20;
                        int start_m2=(chat_page_index*MAX_MSG_PAGE);
                        int end_m2=start_m2+MAX_MSG_PAGE;
                        if(end_m2>nb_messages) end_m2=nb_messages;
                        int yy2=28+8;
                        int i2;
                        for(i2=start_m2;i2<end_m2;i2++){
                            if(historique[i2].supprime){yy2+=38;continue;}
                            bool est_img2=(strncmp(historique[i2].texte,"[IMG]",5)==0);
                            bool est_stk2=(strncmp(historique[i2].texte,"[STK]",5)==0);
                            int bh3;
                            if(est_img2||est_stk2) bh3=90;
                            else{int tw=al_get_text_width(font,historique[i2].texte);bh3=((tw>max_bubble_w2)?(tw/max_bubble_w2)+1:1)*ligne_h2+20;}
                            if(ev.mouse.y>=yy2&&ev.mouse.y<=yy2+bh3){
                                /* Vérifier si clic sur le bouton DEL (gauche de la bulle MOI) */
                                if(historique[i2].est_moi){
                                    int pos_x2=W-max_bubble_w2-62;
                                    if(ev.mouse.x>pos_x2-36&&ev.mouse.x<pos_x2-6){
                                        supprimer_message(i2);
                                    }
                                }
                                break;
                            }
                            yy2+=bh3+28;
                        }
                    }
                    /* --- Pagination < > --- */
                    else if(ev.mouse.y>H-183&&ev.mouse.y<H-161){
                        if(ev.mouse.x>SIDEBAR_W+6&&ev.mouse.x<SIDEBAR_W+50){
                            if(chat_page_index>0) chat_page_index--;
                        }
                        if(ev.mouse.x>W-52&&ev.mouse.x<W-6){
                            if(chat_page_index<max_pages3-1) chat_page_index++;
                        }
                    }
                    /* --- Zone saisie: 3 boutons (emoji / sticker / image) --- */
                    else if(ev.mouse.y>=bar_y&&ev.mouse.y<=bar_y+56){
                        int btn_w2=44,btn_gap2=4;
                        int btn3_x2=W-btn_w2-6;
                        int btn2_x2=btn3_x2-btn_w2-btn_gap2;
                        int btn1_x2=btn2_x2-btn_w2-btn_gap2;
                        int field_x2=SIDEBAR_W+8;
                        int field_w2=btn1_x2-field_x2-btn_gap2;
                        if(ev.mouse.x>=field_x2&&ev.mouse.x<=field_x2+field_w2){
                            focus_champ=5; emoji_panel_ouvert=false; sticker_panel_ouvert=false;
                        } else if(ev.mouse.x>btn1_x2&&ev.mouse.x<btn1_x2+btn_w2){
                            emoji_panel_ouvert=!emoji_panel_ouvert; sticker_panel_ouvert=false; focus_champ=5;
                        } else if(ev.mouse.x>btn2_x2&&ev.mouse.x<btn2_x2+btn_w2){
                            sticker_panel_ouvert=!sticker_panel_ouvert; emoji_panel_ouvert=false; focus_champ=5;
                        } else if(ev.mouse.x>btn3_x2&&ev.mouse.x<btn3_x2+btn_w2){
                            emoji_panel_ouvert=false; sticker_panel_ouvert=false;
                            char img_sel[512]="";
                            if(ouvrir_selecteur_image(img_sel,sizeof(img_sel))){
                                /* Afficher localement */
                                char img_msg[512];
                                snprintf(img_msg,sizeof(img_msg),"[IMG]%s",img_sel);
                                if(nb_messages<100){
                                    char t_buf[10]; obtenir_temps_str(t_buf);
                                    historique[nb_messages].est_moi=true;
                                    strncpy(historique[nb_messages].texte,img_msg,159);
                                    historique[nb_messages].texte[159]='\0';
                                    strcpy(historique[nb_messages++].heure,t_buf);
                                    chat_page_index=(nb_messages-1)/MAX_MSG_PAGE;
                                }
                                if(!chat_avec_ia){
                                    /* Déterminer le pair cible */
                                    int pair_cible=-1;
                                    if(utilisateur_selectionne>=2){
                                        int pn=utilisateur_selectionne-2;
                                        if(pn<nb_pairs) pair_cible=pn;
                                    }
                                    sprintf(notif_text,"Envoi image en cours...");
                                    notif_timer=al_get_time()+2;
                                    envoyer_image_reseau_to(img_sel,pair_cible);
                                }
                            }
                        }
                    }
                    /* --- Panel Emoji: clic sur emoji --- */
                    else if(emoji_panel_ouvert&&ev.mouse.y>=bar_y-148&&ev.mouse.y<bar_y){
                        int ep_x2=SIDEBAR_W+8,ep_w2=W-SIDEBAR_W-16;
                        int cols2=10,esz2=(ep_w2-16)/cols2;
                        const char* emj[]={":-) ",":D ",":-P",":-( ",";-) ",":o ",":-|","<3 ","^_^","xD ",
                                           "o_O","T_T","B-)",":-*","zzz","(y) ","!! ","?? ","...","   "};
                        int ei3;
                        for(ei3=0;ei3<20;ei3++){
                            int bx3=ep_x2+8+(ei3%cols2)*esz2, by3=(bar_y-148)+26+(ei3/cols2)*52;
                            if(ev.mouse.x>bx3&&ev.mouse.x<bx3+esz2-2&&ev.mouse.y>by3&&ev.mouse.y<by3+46){
                                int cl=strlen(input_chat),el=strlen(emj[ei3]);
                                if(cl+el<127) strcat(input_chat,emj[ei3]);
                                emoji_panel_ouvert=false; focus_champ=5; break;
                            }
                        }
                    }
                    /* --- Panel Sticker: clic pour envoyer --- */
                    else if(sticker_panel_ouvert&&nb_stickers>0&&ev.mouse.y>=bar_y-210&&ev.mouse.y<bar_y){
                        int sp_x2=SIDEBAR_W+8,sp_y2=bar_y-210,sp_w2=W-SIDEBAR_W-16;
                        int stk_sz2=80,stk_cols2=(sp_w2-12)/stk_sz2;
                        int si5;
                        for(si5=0;si5<nb_stickers;si5++){
                            int sx3=sp_x2+6+(si5%stk_cols2)*stk_sz2;
                            int sy3=sp_y2+26+(si5/stk_cols2)*stk_sz2;
                            if(sy3+stk_sz2>sp_y2+204) break;
                            if(ev.mouse.x>sx3&&ev.mouse.x<sx3+stk_sz2-4&&ev.mouse.y>sy3&&ev.mouse.y<sy3+stk_sz2-4){
                                char stk_msg[256];
                                snprintf(stk_msg,sizeof(stk_msg),"[STK]stikers/%s.png",sticker_noms[si5]);
                                if(nb_messages<100){
                                    char t_buf[10];obtenir_temps_str(t_buf);
                                    historique[nb_messages].est_moi=true;
                                    strncpy(historique[nb_messages].texte,stk_msg,159);
                                    historique[nb_messages].texte[159]='\0';
                                    strcpy(historique[nb_messages++].heure,t_buf);
                                    chat_page_index=(nb_messages-1)/MAX_MSG_PAGE;
                                    if(!chat_avec_ia){
                                        /* Envelopper dans MSG: pour le routage */
                                        char dest_ps[64]="*";
                                        int pidx=-1;
                                        if(utilisateur_selectionne>=2){
                                            int pn=utilisateur_selectionne-2;
                                            if(pn<nb_pairs){strncpy(dest_ps,pairs[pn].pseudo,63);pidx=pn;}
                                        }
                                        char pkt2[512];
                                        snprintf(pkt2,sizeof(pkt2),"MSG:%s:%s:%s",
                                            dest_ps,strlen(email_text)>0?email_text:"Anonyme",stk_msg);
                                        if(pidx>=0) envoyer_prive(pkt2,pidx);
                                        else envoyer_broadcast(pkt2);
                                    }
                                }
                                sticker_panel_ouvert=false; break;
                            }
                        }
                    }
                    else { emoji_panel_ouvert=false; sticker_panel_ouvert=false; }
                }
                else if(etat_actuel==PAGE_REGISTER){
                    if(ev.mouse.y>200&&ev.mouse.y<250) focus_champ=2;
                    else if(ev.mouse.y>300&&ev.mouse.y<350) focus_champ=3;
                    else if(ev.mouse.y>400&&ev.mouse.y<450) focus_champ=4;
                    else if(ev.mouse.x>65&&ev.mouse.x<200&&ev.mouse.y>470&&ev.mouse.y<510){etat_actuel=PAGE_LOGIN;reg_nom[0]='\0';reg_user[0]='\0';reg_pass[0]='\0';}
                    else if(ev.mouse.y>550&&ev.mouse.y<610){
                        if(strlen(reg_user)==0||strlen(reg_pass)==0||strlen(reg_nom)==0){sprintf(notif_text,"Veuillez remplir tous les champs");notif_timer=al_get_time()+2.5;}
                        else if(strlen(reg_pass)<4){sprintf(notif_text,"Mot de passe trop court (4 car. min)");notif_timer=al_get_time()+2.5;}
                        else if(identifiant_existe(reg_user)){sprintf(notif_text,"Identifiant deja utilise !");notif_timer=al_get_time()+2.5;}
                        else{sauvegarder_utilisateur(reg_nom,reg_user,reg_pass);account_exists=true;sprintf(notif_text,"Compte cree ! Vous pouvez vous connecter.");notif_timer=al_get_time()+3.0;etat_actuel=PAGE_LOGIN;}
                    }
                }
                else if(etat_actuel==PAGE_FORGOT){
                    if(ev.mouse.y>300&&ev.mouse.y<350) focus_champ=11;
                    else if(ev.mouse.y>400&&ev.mouse.y<460){if(identifiant_existe(forgot_user_input))strcpy(forgot_result,"Compte trouve. Contactez l'admin pour reinitialiser.");else strcpy(forgot_result,"Identifiant inconnu !");}
                    else if(ev.mouse.y>600) etat_actuel=PAGE_LOGIN;
                }
                else if(etat_actuel==PAGE_PAYMENT){
                    if(ev.mouse.x>100&&ev.mouse.x<300&&ev.mouse.y>150&&ev.mouse.y<350){selected_payment_method=PAY_BANK;focus_champ=200;}
                    else if(ev.mouse.x>350&&ev.mouse.x<550&&ev.mouse.y>150&&ev.mouse.y<350){selected_payment_method=PAY_MOMO;focus_champ=200;}
                    else if(ev.mouse.x>600&&ev.mouse.x<800&&ev.mouse.y>150&&ev.mouse.y<350){selected_payment_method=PAY_MTN;focus_champ=200;}
                    else if(ev.mouse.x>W/2-100&&ev.mouse.x<W/2+100&&ev.mouse.y>500&&ev.mouse.y<560){if(selected_payment_method!=PAY_METHOD_NONE&&strlen(payment_number)>0){payment_validated=true;payment_animation_start=al_get_time();payment_animation_timer=al_get_time()+2.0;waiting_for_receipt=true;}else{sprintf(notif_text,"Veuillez choisir un mode et entrer votre numero");notif_timer=al_get_time()+2.0;}}
                    else if(ev.mouse.x>50&&ev.mouse.x<150&&ev.mouse.y>H-100&&ev.mouse.y<H-50){etat_actuel=PAGE_PARKING;show_booking_form=false;booking_form_ouvert_par_clic=false;selected_payment_method=PAY_METHOD_NONE;payment_number[0]='\0';payment_validated=false;waiting_for_receipt=false;}
                }
                else if(etat_actuel==PAGE_PARKING){
                    if(ev.mouse.x>W-230&&ev.mouse.x<W-20&&ev.mouse.y>20&&ev.mouse.y<80){etat_actuel=PAGE_ENTRETIEN;entretien_piece_select=-1;entretien_piece_survol=-1;}
                    if(show_booking_form&&booking_form_ouvert_par_clic){
                        /* Bouton X fermeture */
                        int bx=W/2+222,by=97;
                        if(ev.mouse.x>bx-18&&ev.mouse.x<bx+18&&ev.mouse.y>by&&ev.mouse.y<by+36){show_booking_form=false;booking_form_ouvert_par_clic=false;focus_champ=-1;}
                        else if(ev.mouse.y>270&&ev.mouse.y<310) type_vehicule_idx=(type_vehicule_idx+1)%5;
                        else if(ev.mouse.y>340&&ev.mouse.y<380) focus_champ=101;
                        else if(ev.mouse.y>410&&ev.mouse.y<450) focus_champ=102;
                        else if(ev.mouse.y>480&&ev.mouse.y<520) focus_champ=103;
                        else if(ev.mouse.x>W/2-100&&ev.mouse.x<W/2+100&&ev.mouse.y>560&&ev.mouse.y<610){
                            if(strlen(marque_vehicule)==0||strlen(matricule_vehicule)==0||strlen(date_liberation_input)==0){sprintf(notif_text,"Veuillez remplir tous les champs");notif_timer=al_get_time()+2.0;}
                            else if(!valider_matricule(matricule_vehicule)){sprintf(notif_text,"Matricule invalide (ex: AB-1234, 5-10 chars)");notif_timer=al_get_time()+2.5;}
                            else{etat_actuel=PAGE_PAYMENT;focus_champ=-1;selected_payment_method=PAY_METHOD_NONE;payment_number[0]='\0';payment_validated=false;waiting_for_receipt=false;}
                        }
                    } else if(!show_booking_form){
                        int i;
                        for(i=0;i<PLACES;i++){
                            int px_park=45+(i%2)*395,py_park=100+(i/2)*95;
                            if(ev.mouse.x>px_park&&ev.mouse.x<px_park+350&&ev.mouse.y>py_park&&ev.mouse.y<py_park+80){
                                if(!etat_parking[i].occupee){temp_place_id=i;show_booking_form=true;booking_form_ouvert_par_clic=true;marque_vehicule[0]='\0';matricule_vehicule[0]='\0';date_liberation_input[0]='\0';type_vehicule_idx=0;}
                                else{if(strcmp(etat_parking[i].proprio,email_text)==0){etat_parking[i].occupee=false;sauvegarder_parking();update_access_rights();char sync_msg[128];sprintf(sync_msg,"PK:%d:0:%s:none:none:none",i,email_text);envoyer_broadcast(sync_msg);sprintf(notif_text,"Place %d liberee.",i+1);}else sprintf(notif_text,"Place de %s (Verrouillee)",etat_parking[i].proprio);notif_timer=al_get_time()+3.0;}
                            }
                        }
                    }
                }
                else {
                    if(ev.mouse.x>30&&ev.mouse.x<80&&ev.mouse.y>30&&ev.mouse.y<80) sidebar_ouverte=true;
                    if(sidebar_ouverte&&ev.mouse.x>340&&ev.mouse.x<390) sidebar_ouverte=false;
                    if(sidebar_ouverte&&ev.mouse.x>20&&ev.mouse.x<300&&ev.mouse.y>160&&ev.mouse.y<195){sidebar_ouverte=false;email_text[0]='\0';pass_text[0]='\0';a_reserve=false;login_error=false;focus_champ=0;nb_messages=0;messages_non_lus=0;input_chat[0]='\0';bulle_ia.actif=false;etat_actuel=PAGE_LOGIN;sprintf(notif_text,"Deconnexion reussie.");notif_timer=al_get_time()+2.0;}
                    if(sidebar_ouverte&&ev.mouse.x>20&&ev.mouse.x<300&&ev.mouse.y>200&&ev.mouse.y<235){sidebar_ouverte=false;etat_actuel=PAGE_PARKING;show_booking_form=false;booking_form_ouvert_par_clic=false;}

                    if(etat_actuel==PAGE_DASHBOARD){
                        if(ev.mouse.x>90&&ev.mouse.x<W-40&&ev.mouse.y>25&&ev.mouse.y<75) focus_champ=10; else focus_champ=-1;
                        float fab_x=(float)W-70.0f,fab_y=(float)H-150.0f;
                        if(ev.mouse.x>fab_x-30&&ev.mouse.x<fab_x+30&&ev.mouse.y>fab_y-30&&ev.mouse.y<fab_y+30) fab_menu_ouvert=!fab_menu_ouvert;
                        if(fab_menu_ouvert){
                            if(ev.mouse.x>W-200&&ev.mouse.x<W-70&&ev.mouse.y>H-220&&ev.mouse.y<H-185){etat_actuel=PAGE_PARKING;fab_menu_ouvert=false;}
                            if(ev.mouse.x>W-200&&ev.mouse.x<W-70&&ev.mouse.y>H-270&&ev.mouse.y<H-235){etat_actuel=PAGE_ECHANGE;focus_champ=5;fab_menu_ouvert=false;}
                            if(ev.mouse.x>W-200&&ev.mouse.x<W-70&&ev.mouse.y>H-320&&ev.mouse.y<H-285){etat_actuel=PAGE_ENTRETIEN;fab_menu_ouvert=false;}
                        }
                    }
                    if(etat_actuel==PAGE_ENTRETIEN){
                        if(ev.mouse.x>20&&ev.mouse.x<200&&ev.mouse.y>H-100&&ev.mouse.y<H-50) etat_actuel=PAGE_PARKING;
                        int img_w2=W-380,img_h2=H-240;float sx2=(float)img_w2/1400.0f,sy2=(float)img_h2/750.0f;int zi2;
                        for(zi2=0;zi2<NB_ZONES;zi2++){int cx2=20+(int)(zones_voiture[zi2].cx*sx2),cy2=60+(int)(zones_voiture[zi2].cy*sy2),r2=(int)(zones_voiture[zi2].r*(sx2+sy2)/2.0f)+4,dx2=ev.mouse.x-cx2,dy2=ev.mouse.y-cy2;if(dx2*dx2+dy2*dy2<=r2*r2){entretien_piece_select=zi2;break;}}
                    }

                    /* Clic carte monde RPG - vraie carte Afrique */
                    if(etat_actuel==PAGE_JEUX&&jeu_selectionne==5&&!mode_selection&&lieu_actuel==LIEU_MENU){
                        typedef struct{float nx,ny;LieuJeu lieu;const char*nom;} MapPt;
                        MapPt all_pays[]={
                            {0.1284f,0.1381f,LIEU_RABAT,       "Rabat - Maroc"},
                            {0.2782f,0.1319f,LIEU_ALGER,       "Alger - Algerie"},
                            {0.3709f,0.1266f,LIEU_TUNIS,       "Tunis - Tunisie"},
                            {0.4280f,0.1872f,LIEU_TRIPOLI,     "Tripoli - Libye"},
                            {0.5563f,0.2094f,LIEU_CAIRO,       "Le Caire - Egypte"},
                            {0.0250f,0.3476f,LIEU_PRAIA,       "Praia - Cap-Vert"},
                            {0.1106f,0.2941f,LIEU_DAKAR,       "Nouakchott - Mauritanie"},
                            {0.0820f,0.3654f,LIEU_DAKAR,       "Dakar - Senegal"},
                            {0.0820f,0.3922f,LIEU_BANJUL,      "Banjul - Gambie"},
                            {0.0820f,0.4189f,LIEU_BISSAU,      "Bissau - Guinee-Bissau"},
                            {0.0927f,0.4545f,LIEU_CONAKRY,     "Conakry - Guinee"},
                            {0.0892f,0.4857f,LIEU_FREETOWN,    "Freetown - Sierra Leone"},
                            {0.0999f,0.5152f,LIEU_MONROVIA,    "Monrovia - Liberia"},
                            {0.1890f,0.3342f,LIEU_BAMAKO,      "Bamako - Mali"},
                            {0.2354f,0.4011f,LIEU_OUAGA,       "Ouagadougou - Burkina Faso"},
                            {0.1569f,0.4724f,LIEU_ABIDJAN,     "Yamoussoukro - Cote d'Ivoire"},
                            {0.1997f,0.4813f,LIEU_ACCRA,       "Accra - Ghana"},
                            {0.2247f,0.4724f,LIEU_LOME,        "Lome - Togo"},
                            {0.2461f,0.4545f,LIEU_PORTO_NOVO,  "Porto-Novo - Benin"},
                            {0.2853f,0.4367f,LIEU_ABUJA,       "Abuja - Nigeria"},
                            {0.2853f,0.3298f,LIEU_NIAMEY,      "Niamey - Niger"},
                            {0.5136f,0.3075f,LIEU_KHARTOUM,    "Khartoum - Soudan"},
                            {0.3780f,0.3476f,LIEU_NDJAMENA,    "N'Djamena - Tchad"},
                            {0.4101f,0.4412f,LIEU_BANGUI,      "Bangui - Centrafrique"},
                            {0.3210f,0.4813f,LIEU_YAOUNDE,     "Yaounde - Cameroun"},
                            {0.2996f,0.5080f,LIEU_MALABO,      "Malabo - Guinee Equatoriale"},
                            {0.3103f,0.5303f,LIEU_LIBREVILLE,  "Libreville - Gabon"},
                            {0.2782f,0.5392f,LIEU_SAO_TOME,    "Sao Tome - Sao Tome"},
                            {0.3638f,0.5526f,LIEU_BRAZZAVILLE, "Brazzaville - Congo"},
                            {0.4101f,0.5704f,LIEU_KINSHASA,    "Kinshasa - RD Congo"},
                            {0.5777f,0.3387f,LIEU_ASMARA,      "Asmara - Erythree"},
                            {0.6134f,0.3743f,LIEU_DJIBOUTI,    "Djibouti"},
                            {0.5849f,0.4011f,LIEU_ADDIS,       "Addis-Abeba - Ethiopie"},
                            {0.6419f,0.4456f,LIEU_MOGADISCIO,  "Mogadiscio - Somalie"},
                            {0.4850f,0.4189f,LIEU_JUBA,        "Juba - Soudan du Sud"},
                            {0.5207f,0.4813f,LIEU_KAMPALA,     "Kampala - Ouganda"},
                            {0.5207f,0.5214f,LIEU_KIGALI,      "Kigali - Rwanda"},
                            {0.5136f,0.5481f,LIEU_BUJUMBURA,   "Bujumbura - Burundi"},
                            {0.5706f,0.5080f,LIEU_NAIROBI,     "Nairobi - Kenya"},
                            {0.5421f,0.5793f,LIEU_DODOMA,      "Dodoma - Tanzanie"},
                            {0.6633f,0.6061f,LIEU_MORONI,      "Moroni - Comores"},
                            {0.7275f,0.5080f,LIEU_VICTORIA,    "Victoria - Seychelles"},
                            {0.6776f,0.6774f,LIEU_ANTANANARIVO,"Antananarivo - Madagascar"},
                            {0.7489f,0.7308f,LIEU_PORT_LOUIS,  "Port-Louis - Maurice"},
                            {0.3495f,0.6417f,LIEU_LUANDA,      "Luanda - Angola"},
                            {0.4708f,0.6506f,LIEU_LUSAKA,      "Lusaka - Zambie"},
                            {0.5278f,0.6506f,LIEU_LILONGWE,    "Lilongwe - Malawi"},
                            {0.5563f,0.7041f,LIEU_MAPUTO,      "Maputo - Mozambique"},
                            {0.4993f,0.6952f,LIEU_HARARE,      "Harare - Zimbabwe"},
                            {0.3887f,0.7308f,LIEU_WINDHOEK,    "Windhoek - Namibie"},
                            {0.4565f,0.7487f,LIEU_GABORONE,    "Gaborone - Botswana"},
                            {0.4636f,0.8111f,LIEU_JOHANNESBURG,"Pretoria - Afrique du Sud"},
                            {0.4922f,0.8378f,LIEU_MASERU,      "Maseru - Lesotho"},
                            {0.5207f,0.8021f,LIEU_MBABANE,     "Mbabane - Eswatini"},
                        };
                        int nb_all=(int)(sizeof(all_pays)/sizeof(all_pays[0]));
                        int mi;
                        for(mi=0;mi<nb_all;mi++){
                            int px=(int)(all_pays[mi].nx*W);
                            int py=(int)(all_pays[mi].ny*H);
                            int dx3=ev.mouse.x-px, dy3=ev.mouse.y-py;
                            if(dx3*dx3+dy3*dy3<=196){ /* rayon 14px */
                                lieu_actuel=all_pays[mi].lieu;
                                rpg_px=W/2; rpg_py=H/2;
                                etudiant_selectionne_inge1=-1;
                                etudiant_selectionne_inge2=-1;
                                rpg_xp+=20;
                                rpg_argent+=100;
                                sprintf(rpg_notif,"Bienvenue a %s ! +20 XP, +100 FCFA",
                                    all_pays[mi].nom);
                                rpg_notif_timer=al_get_time()+4;
                                break;
                            }
                        }
                    }
                    /* Clic etudiants INGE1 */
                    if(etat_actuel==PAGE_JEUX&&jeu_selectionne==5&&!mode_selection&&lieu_actuel==LIEU_INGE1){
                        /* Fermer bulle */
                        if(etudiant_selectionne_inge1>=0){float bw_c=W-80;if(ev.mouse.x>40+bw_c-24&&ev.mouse.x<40+bw_c-4&&ev.mouse.y>H-290&&ev.mouse.y<H-270){etudiant_selectionne_inge1=-1;goto skip_select_inge1;}}
                        {int ei;for(ei=0;ei<NB_ETUDIANTS_INGE1;ei++){float dx=ev.mouse.x-etudiants_inge1[ei].x,dy=ev.mouse.y-etudiants_inge1[ei].y;if(dx*dx+dy*dy<=24*24){etudiant_selectionne_inge1=ei;etudiant_dialogue_timer=al_get_time()+9.0;rpg_xp+=3;sprintf(rpg_notif,"Conversation avec %s ! +3 XP",etudiants_inge1[ei].prenom);rpg_notif_timer=al_get_time()+2;break;}}}
                        skip_select_inge1:;
                    }

                    /* Clic etudiants INGE2 */
                    if(etat_actuel==PAGE_JEUX&&jeu_selectionne==5&&!mode_selection&&lieu_actuel==LIEU_INGE2){
                        if(etudiant_selectionne_inge2>=0){float bw_c=W-80;if(ev.mouse.x>40+bw_c-24&&ev.mouse.x<40+bw_c-4&&ev.mouse.y>H-280&&ev.mouse.y<H-262){etudiant_selectionne_inge2=-1;goto skip_select_inge2;}}
                        {int ei;for(ei=0;ei<NB_ETUDIANTS_INGE2;ei++){float dx=ev.mouse.x-etudiants_inge2[ei].x,dy=ev.mouse.y-etudiants_inge2[ei].y;if(dx*dx+dy*dy<=24*24){etudiant_selectionne_inge2=ei;etudiant_dialogue_timer2=al_get_time()+9.0;rpg_xp+=4;sprintf(rpg_notif,"Conversation avec %s ! +4 XP",etudiants_inge2[ei].prenom);rpg_notif_timer=al_get_time()+2;break;}}}
                        skip_select_inge2:;
                    }

                    if(etat_actuel==PAGE_JEUX&&!en_chargement&&!game_over&&a_reserve){
                        if(jeu_selectionne==-1){int i;for(i=0;i<6;i++) if(ev.mouse.x>20&&ev.mouse.x<240&&ev.mouse.y>120+i*90&&ev.mouse.y<120+i*90+70){jeu_selectionne=i;en_chargement=true;loading_progress=0;}}
                        else if(jeu_selectionne==5&&mode_selection){
                            int p2;
                            for(p2=0;p2<NB_PERSOS;p2++){int px_p=300+(p2%2)*250,py_p=100+(p2/2)*130;if(ev.mouse.x>px_p&&ev.mouse.x<px_p+200&&ev.mouse.y>py_p&&ev.mouse.y<py_p+100){m_equipe[nb_perso_sel].nom=noms_persos[p2];m_equipe[nb_perso_sel].vie=100.0;m_equipe[nb_perso_sel].id_img=p2;int r=rand()%NB_PERSOS;machine_equipe[nb_perso_sel].nom=noms_persos[r];machine_equipe[nb_perso_sel].vie=100.0;machine_equipe[nb_perso_sel].id_img=r;nb_perso_sel++;if(nb_perso_sel>=4)mode_selection=false;}}
                        }
                    }
                }
            }
        }

        int newW=al_get_display_width(disp),newH=al_get_display_height(disp);
        if(newW!=oldW||newH!=oldH){oldW=newW;oldH=newH;W=newW;H=newH;al_clear_to_color(al_map_rgb(0,0,0));}

        al_clear_to_color(al_map_rgb(0,0,0));

        if(en_chargement){
            al_draw_filled_rectangle(0,0,W,H,al_map_rgb(10,15,40));
            if(bg_jeux_main) draw_background_preserve_aspect(bg_jeux_main,W,H);
            al_draw_filled_rounded_rectangle(W/2-200,H-170,W/2+200,H-130,10,10,al_map_rgba(0,0,0,180));
            al_draw_filled_rounded_rectangle(W/2-195,H-165,W/2-195+(390*loading_progress),H-135,8,8,G_GREEN);
            loading_progress+=0.005;
            if(loading_progress>=1.0){
                en_chargement=false;game_over=false;
                if(jeu_selectionne==1){snake_len=5;snake_score=0;snake_speed=0.15;snake_level=1;int s;for(s=0;s<snake_len;s++){snake_x[s]=10-s;snake_y[s]=10;}apple_x=15;apple_y=15;}
                if(jeu_selectionne==0){tetris_score=0;tetris_speed=0.6;tetris_level=1;int i,j;for(i=0;i<T_H;i++) for(j=0;j<T_W;j++) grille_tetris[i][j]=0;nouveau_tetris();}
                if(jeu_selectionne==5){nb_perso_sel=0;round_actuel=0;combat_timer=60.0;mode_selection=true;perso_selectionne=-1;lieu_actuel=LIEU_MENU;rpg_pv=100;rpg_pv_max=100;rpg_argent=500;rpg_xp=0;rpg_px=400;rpg_py=300;rpg_move_up=rpg_move_down=rpg_move_left=rpg_move_right=false;etudiant_selectionne_inge1=-1;etudiant_selectionne_inge2=-1;sel_scroll_kbd=0.0f;}
            }
        } else {
            switch(etat_actuel){
            case PAGE_SPLASH:
                draw_background_preserve_aspect(bg_splash,W,H);
                {int i;for(i=0;i<4;i++){float bounce=sin(al_get_time()*4+i)*15;ALLEGRO_COLOR b_cols[]={G_BLUE,G_RED,G_YELLOW,G_GREEN};al_draw_filled_circle(W/2-70+(i*45),H-150+bounce,12,b_cols[i]);}}
                if(al_get_time()-splash_start_time>3.0) etat_actuel=PAGE_LOGIN;
                break;

            case PAGE_LOGIN:
                draw_background_preserve_aspect(bg_p1,W,H);
                al_draw_filled_rounded_rectangle(50,80,W-50,720,15,15,al_map_rgba(255,255,255,180));
                al_draw_text(font,COL_TEXT_DARK,70,315,0,"Identifiant");
                al_draw_filled_rounded_rectangle(65,345,W-65,395,8,8,COL_LIGHT_BLUE);
                al_draw_text(font,COL_TEXT_DARK,85,358,0,email_text);
                if(focus_champ==0) draw_cursor(85+al_get_text_width(font,email_text),355,30);
                al_draw_text(font,COL_TEXT_DARK,70,415,0,"Mot de passe");
                al_draw_filled_rounded_rectangle(65,445,W-65,495,8,8,COL_LIGHT_BLUE);
                {char pd[64]="";int j;for(j=0;j<(int)strlen(pass_text);j++) strcat(pd,"*");al_draw_text(font,COL_TEXT_DARK,85,458,0,pd);if(focus_champ==1) draw_cursor(85+al_get_text_width(font,pd),455,30);}
                al_draw_text(font_ui,COL_MAIN_BLUE,70,515,0,"Je suis un nouvel utilisateur");
                al_draw_text(font_ui,COL_MAIN_BLUE,W-70,515,ALLEGRO_ALIGN_RIGHT,"Mot de passe oublie ?");
                if(login_error) al_draw_text(font_ui,G_RED,W/2,560,ALLEGRO_ALIGN_CENTER,"Un element est incorrect");
                al_draw_filled_rounded_rectangle(100,600,W-100,660,10,10,COL_MAIN_BLUE);
                al_draw_text(font,COL_WHITE,W/2,618,ALLEGRO_ALIGN_CENTER,"Se connecter");
                break;

            case PAGE_REGISTER:
                draw_background_preserve_aspect(bg_p1,W,H);
                al_draw_filled_rounded_rectangle(50,50,W-50,750,15,15,al_map_rgba(255,255,255,200));
                al_draw_text(font_big,COL_MAIN_BLUE,W/2,80,ALLEGRO_ALIGN_CENTER,"INSCRIPTION");
                al_draw_text(font,COL_TEXT_DARK,70,170,0,"Nom complet");
                al_draw_filled_rounded_rectangle(65,200,W-65,250,8,8,(focus_champ==2)?al_map_rgb(200,220,255):COL_LIGHT_BLUE);
                al_draw_text(font,COL_TEXT_DARK,85,212,0,reg_nom);if(focus_champ==2) draw_cursor(85+al_get_text_width(font,reg_nom),208,30);
                al_draw_text(font,COL_TEXT_DARK,70,270,0,"Identifiant");
                al_draw_filled_rounded_rectangle(65,300,W-65,350,8,8,(focus_champ==3)?al_map_rgb(200,220,255):COL_LIGHT_BLUE);
                al_draw_text(font,COL_TEXT_DARK,85,312,0,reg_user);if(focus_champ==3) draw_cursor(85+al_get_text_width(font,reg_user),308,30);
                al_draw_text(font,COL_TEXT_DARK,70,370,0,"Mot de passe (4 car. min)");
                al_draw_filled_rounded_rectangle(65,400,W-65,450,8,8,(focus_champ==4)?al_map_rgb(200,220,255):COL_LIGHT_BLUE);
                {char rd[64]="";int ri;for(ri=0;ri<(int)strlen(reg_pass);ri++) strcat(rd,"*");al_draw_text(font,COL_TEXT_DARK,85,412,0,rd);if(focus_champ==4) draw_cursor(85+al_get_text_width(font,rd),408,30);}
                al_draw_filled_rounded_rectangle(65,470,200,510,8,8,al_map_rgba(200,200,200,200));
                al_draw_text(font_ui,COL_TEXT_DARK,132,482,ALLEGRO_ALIGN_CENTER,"Retour");
                al_draw_filled_rounded_rectangle(100,550,W-100,610,10,10,G_GREEN);
                al_draw_text(font,COL_WHITE,W/2,568,ALLEGRO_ALIGN_CENTER,"Creer mon compte");
                break;

            case PAGE_FORGOT:
                draw_background_preserve_aspect(bg_p1,W,H);
                al_draw_filled_rounded_rectangle(50,150,W-50,650,15,15,al_map_rgba(255,255,255,220));
                al_draw_text(font_big,COL_TEXT_DARK,W/2,200,1,"RECUPERATION");
                al_draw_text(font,COL_TEXT_DARK,70,270,0,"Identifiant :");
                al_draw_filled_rounded_rectangle(65,300,W-65,350,8,8,COL_LIGHT_BLUE);
                al_draw_text(font,COL_TEXT_DARK,85,312,0,forgot_user_input);
                al_draw_filled_rounded_rectangle(100,400,W-100,460,10,10,COL_MAIN_BLUE);
                al_draw_text(font,COL_WHITE,W/2,418,1,"Chercher");
                al_draw_text(font,G_BLUE,W/2,520,1,forgot_result);
                al_draw_text(font_ui,COL_TEXT_LIGHT,W/2,620,1,"Cliquez en bas pour retour");
                break;

            case PAGE_DASHBOARD:
                draw_background_preserve_aspect(bg_p2,W,H);
                al_draw_filled_rounded_rectangle(90,25,W-40,75,25,25,al_map_rgba(255,255,255,220));
                if(strlen(search_text)==0&&focus_champ!=10) al_draw_text(font,COL_TEXT_LIGHT,120,38,0,"Parler a Rebecca...");
                else al_draw_text(font,COL_TEXT_DARK,120,38,0,search_text);
                if(focus_champ==10) draw_cursor(120+al_get_text_width(font,search_text),35,30);
                draw_top_icons();
                if(al_get_time()-last_info_switch>5.0){info_index=(info_index+1)%4;last_info_switch=al_get_time();}
                al_draw_filled_rounded_rectangle(100,100,W-100,150,10,10,al_map_rgba(0,0,0,150));
                al_draw_text(font_ui,COL_WHITE,W/2,115,ALLEGRO_ALIGN_CENTER,infos_parking[info_index]);
                al_draw_filled_rounded_rectangle(100,180,W-100,260,20,20,al_map_rgba(29,78,216,180));
                al_draw_textf(font_big,COL_WHITE,W/2,200,ALLEGRO_ALIGN_CENTER,"Bienvenue %s",email_text);
                draw_ai_bubble(80,H-150);
                draw_bottom_nav(); draw_floating_action_button();
                break;

            case PAGE_PARKING:
                draw_background_preserve_aspect(bg_p3,W,H);
                draw_top_icons();
                al_draw_filled_rounded_rectangle(W-230,20,W-20,80,30,30,G_YELLOW);
                al_draw_text(font_ui,COL_TEXT_DARK,W-125,42,1,"Reparage & Entretien");
                {int i;for(i=0;i<PLACES;i++){int px_park=45+(i%2)*395,py_park=100+(i/2)*95;ALLEGRO_COLOR cp=etat_parking[i].occupee?COL_RESERVED:al_map_rgba(255,255,255,220);al_draw_filled_rounded_rectangle(px_park,py_park,px_park+350,py_park+80,12,12,cp);if(etat_parking[i].occupee){al_draw_textf(font_ui,COL_WHITE,px_park+10,py_park+10,0,"Place %d - %s",i+1,etat_parking[i].proprio);al_draw_textf(font_ui,COL_WHITE,px_park+10,py_park+30,0,"Arrivee: %s",etat_parking[i].heure_reser);al_draw_textf(font_ui,COL_WHITE,px_park+10,py_park+50,0,"Libere: %s",etat_parking[i].date_liber);}else al_draw_textf(font,COL_TEXT_DARK,px_park+175,py_park+28,1,"PLACE %d [LIBRE]",i+1);}}
                if(show_booking_form && booking_form_ouvert_par_clic){
                    al_draw_filled_rectangle(0,0,W,H,al_map_rgba(0,0,0,150));
                    al_draw_filled_rounded_rectangle(W/2-250,100,W/2+250,700,15,15,COL_WHITE);
                    /* Bouton fermeture X */
                    al_draw_filled_circle(W/2+240,115,18,G_RED);
                    al_draw_text(font_big,COL_WHITE,W/2+240,103,ALLEGRO_ALIGN_CENTER,"x");
                    al_draw_text(font_big,COL_MAIN_BLUE,W/2,130,1,"DETAILS RESERVATION");
                    al_draw_text(font_ui,COL_TEXT_LIGHT,W/2-200,250,0,"Type de Vehicule (cliquer) :");
                    al_draw_filled_rectangle(W/2-200,270,W/2+200,310,COL_LIGHT_BLUE);
                    al_draw_text(font,COL_TEXT_DARK,W/2,282,1,liste_vehicules[type_vehicule_idx]);
                    al_draw_text(font_ui,COL_TEXT_LIGHT,W/2-200,320,0,"Marque :");
                    al_draw_filled_rectangle(W/2-200,340,W/2+200,380,COL_LIGHT_BLUE);
                    al_draw_text(font,COL_TEXT_DARK,W/2-190,352,0,marque_vehicule);if(focus_champ==101) draw_cursor(W/2-190+al_get_text_width(font,marque_vehicule),348,25);
                    al_draw_text(font_ui,COL_TEXT_LIGHT,W/2-200,390,0,"Matricule :");
                    al_draw_filled_rectangle(W/2-200,410,W/2+200,450,COL_LIGHT_BLUE);
                    al_draw_text(font,COL_TEXT_DARK,W/2-190,422,0,matricule_vehicule);if(focus_champ==102) draw_cursor(W/2-190+al_get_text_width(font,matricule_vehicule),418,25);
                    al_draw_text(font_ui,G_RED,W/2-200,460,0,"DATE DE LIBERATION :");
                    al_draw_filled_rectangle(W/2-200,480,W/2+200,520,COL_LIGHT_BLUE);
                    al_draw_text(font,COL_TEXT_DARK,W/2-190,492,0,date_liberation_input);if(focus_champ==103) draw_cursor(W/2-190+al_get_text_width(font,date_liberation_input),488,25);
                    al_draw_filled_rounded_rectangle(W/2-100,580,W/2+100,630,10,10,G_GREEN);
                    al_draw_text(font,COL_WHITE,W/2,598,1,"RESERVER");
                }
                draw_bottom_nav();
                break;

            case PAGE_PAYMENT:{
                al_draw_filled_rectangle(0,0,W,H,al_map_rgba(0,0,0,200));
                al_draw_filled_rounded_rectangle(50,50,W-50,H-50,20,20,COL_WHITE);
                al_draw_text(font_big,COL_MAIN_BLUE,W/2,80,ALLEGRO_ALIGN_CENTER,"MODE DE PAIEMENT");
                int img_w=180,img_h=180;
                if(img_bank) al_draw_scaled_bitmap(img_bank,0,0,al_get_bitmap_width(img_bank),al_get_bitmap_height(img_bank),100,150,img_w,img_h,0); else al_draw_filled_rectangle(100,150,100+img_w,150+img_h,al_map_rgb(200,200,200));
                if(img_momo) al_draw_scaled_bitmap(img_momo,0,0,al_get_bitmap_width(img_momo),al_get_bitmap_height(img_momo),350,150,img_w,img_h,0); else al_draw_filled_rectangle(350,150,350+img_w,150+img_h,al_map_rgb(200,200,200));
                if(img_mtn)  al_draw_scaled_bitmap(img_mtn,0,0,al_get_bitmap_width(img_mtn),al_get_bitmap_height(img_mtn),600,150,img_w,img_h,0); else al_draw_filled_rectangle(600,150,600+img_w,150+img_h,al_map_rgb(200,200,200));
                if(selected_payment_method!=PAY_METHOD_NONE){al_draw_text(font,COL_TEXT_DARK,W/2,380,ALLEGRO_ALIGN_CENTER,"Numero de compte / telephone :");al_draw_filled_rectangle(W/2-200,420,W/2+200,470,COL_LIGHT_BLUE);al_draw_text(font,COL_TEXT_DARK,W/2-180,435,0,payment_number);if(focus_champ==200) draw_cursor(W/2-180+al_get_text_width(font,payment_number),432,30);al_draw_filled_rounded_rectangle(W/2-100,500,W/2+100,560,10,10,G_GREEN);al_draw_text(font,COL_WHITE,W/2,525,ALLEGRO_ALIGN_CENTER,"VALIDER LE PAIEMENT");}
                al_draw_filled_rounded_rectangle(50,H-100,150,H-50,10,10,al_map_rgba(220,220,220,200));
                al_draw_text(font,COL_TEXT_DARK,100,H-85,ALLEGRO_ALIGN_CENTER,"Retour");
                if(payment_validated&&waiting_for_receipt){double now=al_get_time();if(now-payment_animation_start<2.0){al_draw_filled_rectangle(0,0,W,H,al_map_rgba(0,0,0,180));al_draw_text(font_big,G_GREEN,W/2,H/2-30,ALLEGRO_ALIGN_CENTER,"RESERVATION TERMINEE !");al_draw_text(font,COL_WHITE,W/2,H/2+20,ALLEGRO_ALIGN_CENTER,"Generation du recu en cours...");}else{finaliser_reservation();waiting_for_receipt=false;payment_validated=false;}}
            } break;

            case PAGE_ECHANGE:{
                /* ============================================================
                   LAYOUT VERTICAL (haut → bas) :
                   [0 .. H-185]          zone messages
                   [H-185 .. H-160]      barre pagination
                   [H-160 .. H-105]      barre saisie + boutons emoji/image
                   [H-105 .. H]          barre de nav (draw_bottom_nav)
                   ============================================================ */
                draw_background_preserve_aspect(bg_chat,W,H);

                /* --- Sidebar --- */
                al_draw_filled_rectangle(0,0,SIDEBAR_W,H,al_map_rgba(32,44,51,220));
                al_draw_text(font_ui,COLOR_TEXT,20,18,0,"Conversations");
                al_draw_line(0,55,SIDEBAR_W,55,al_map_rgb(50,50,50),1);
                al_draw_filled_rounded_rectangle(4,58,SIDEBAR_W-4,82,4,4,al_map_rgba(0,160,0,60));
                al_draw_textf(font_ui,G_GREEN,10,63,0,"Reseau: %s",peer_hostname);
                {
                    int u;
                    for(u=0;u<nb_utilisateurs;u++){
                        int y_pos=90+u*70;
                        bool selec=(u==utilisateur_selectionne);
                        if(selec) al_draw_filled_rounded_rectangle(2,y_pos-4,SIDEBAR_W-2,y_pos+58,6,6,al_map_rgba(29,78,216,130));
                        ALLEGRO_BITMAP* img_util=(u==0)?img_ia:img_user_autre;
                        draw_profile_bubble(34,y_pos+22,img_util,false);
                        al_draw_text(font_ui,selec?COL_WHITE:COLOR_TEXT,66,y_pos+8,0,utilisateurs[u].nom);
                        ALLEGRO_COLOR dot=utilisateurs[u].connecte?G_GREEN:al_map_rgb(128,128,128);
                        al_draw_filled_circle(66+al_get_text_width(font_ui,utilisateurs[u].nom)+8,y_pos+17,4,dot);
                        if(u==0) al_draw_text(font_ui,al_map_rgb(120,160,255),66,y_pos+28,0,"IA Assistante");
                        else al_draw_textf(font_ui,al_map_rgb(150,150,150),66,y_pos+28,0,"%s",utilisateurs[u].connecte?"En ligne":"Hors ligne");
                        al_draw_line(2,y_pos+60,SIDEBAR_W-2,y_pos+60,al_map_rgba(80,80,80,130),1);
                    }
                }

                /* --- En-tête zone messages --- */
                if(chat_avec_ia) al_draw_text(font_ui,G_BLUE,SIDEBAR_W+10,8,0,"[ Rebecca (IA) ]");
                else al_draw_textf(font_ui,G_GREEN,SIDEBAR_W+10,8,0,"[ %s ]",utilisateurs[utilisateur_selectionne].nom);

                /* --- Zone messages --- */
                {
                    int MSG_ZONE_TOP=28;
                    int MSG_ZONE_BOT=H-185; /* laisse place pagination + saisie + nav */
                    int msg_area_x=SIDEBAR_W+10;
                    int max_bubble_w=W-msg_area_x-80;
                    int ligne_h=20;
                    int max_pages=(nb_messages>0)?(nb_messages-1)/MAX_MSG_PAGE+1:1;
                    if(chat_page_index>=max_pages) chat_page_index=max_pages-1;
                    if(chat_page_index<0) chat_page_index=0;
                    int start_m=chat_page_index*MAX_MSG_PAGE;
                    int end_m=start_m+MAX_MSG_PAGE;
                    if(end_m>nb_messages) end_m=nb_messages;
                    int yy=MSG_ZONE_TOP+8;
                    int i;
                    ALLEGRO_MOUSE_STATE ms_msg; al_get_mouse_state(&ms_msg);
                    for(i=start_m;i<end_m;i++){
                        /* === Message supprimé === */
                        if(historique[i].supprime){
                            al_draw_filled_rounded_rectangle(
                                msg_area_x+50,yy,msg_area_x+50+max_bubble_w,yy+28,
                                6,6,al_map_rgba(100,100,100,80));
                            al_draw_text(font_ui,COL_TEXT_LIGHT,
                                msg_area_x+62,yy+6,0,"[Message supprime]");
                            yy+=38; continue;
                        }

                        bool est_image  =(strncmp(historique[i].texte,"[IMG]",5)==0);
                        bool est_sticker=(strncmp(historique[i].texte,"[STK]",5)==0);
                        int bh2;
                        if(est_image){
                            ALLEGRO_BITMAP* peek=al_load_bitmap(historique[i].texte+5);
                            if(peek){
                                int iw2=al_get_bitmap_width(peek);
                                int ih2=al_get_bitmap_height(peek);
                                int img_max_w=220;
                                float ratio=(float)ih2/iw2;
                                bh2=(int)(img_max_w*ratio);
                                if(bh2>180) bh2=180;
                                if(bh2<60)  bh2=60;
                                al_destroy_bitmap(peek);
                            } else bh2=90;
                        } else if(est_sticker){
                            bh2=90;
                        } else {
                            int txt_w=al_get_text_width(font,historique[i].texte);
                            int nb_lignes=(txt_w>max_bubble_w)?(txt_w/max_bubble_w)+1:1;
                            bh2=nb_lignes*ligne_h+20;
                        }
                        if(yy+bh2>MSG_ZONE_BOT) break;

                        /* Survol pour afficher bouton supprimer */
                        bool survol_msg=(ms_msg.y>=yy&&ms_msg.y<=yy+bh2);

                        /* === Choisir l'avatar du pair === */
                        ALLEGRO_BITMAP* avatar_pair=img_user_autre;
                        /* Chercher si on a l'avatar personnalisé de l'expéditeur */
                        if(!historique[i].est_moi&&strlen(historique[i].expediteur)>0){
                            int pi4;
                            for(pi4=0;pi4<nb_pairs;pi4++){
                                if(strcmp(pairs[pi4].pseudo,historique[i].expediteur)==0){
                                    if(pair_avatars[pi4]) avatar_pair=pair_avatars[pi4];
                                    break;
                                }
                            }
                            if(chat_avec_ia) avatar_pair=img_ia;
                        }

                        if(historique[i].est_moi){
                            /* --- Bulle MOI (droite) --- */
                            if(est_image||est_sticker){
                                int img_bw=(est_sticker)?90:220;
                                int pos_x=W-img_bw-70;
                                al_draw_filled_rounded_rectangle(pos_x-6,yy-4,pos_x+img_bw+6,yy+bh2+4,10,10,COL_MSG_ME);
                                ALLEGRO_BITMAP* bmp_m=al_load_bitmap(historique[i].texte+5);
                                if(bmp_m){draw_image_fit(bmp_m,pos_x,yy,img_bw,bh2);al_destroy_bitmap(bmp_m);}
                                else al_draw_text(font_ui,COL_TEXT_DARK,pos_x+10,yy+bh2/2-8,0,est_sticker?"[Sticker]":"[Image]");
                                draw_profile_bubble(W-38,yy+bh2/2,img_user_moi,false);
                            } else {
                                int pos_x=W-max_bubble_w-62;
                                al_draw_filled_rounded_rectangle(pos_x,yy,W-67,yy+bh2,8,8,COL_MSG_ME);
                                al_draw_multiline_text(font,COL_TEXT_DARK,pos_x+10,yy+8,max_bubble_w-20,ligne_h,0,historique[i].texte);
                                draw_profile_bubble(W-38,yy+bh2/2,img_user_moi,false);
                                /* Bouton supprimer au survol */
                                if(survol_msg){
                                    al_draw_filled_rounded_rectangle(pos_x-36,yy,pos_x-6,yy+bh2,6,6,al_map_rgba(234,67,53,200));
                                    al_draw_text(font_ui,COL_WHITE,pos_x-21,yy+bh2/2-8,ALLEGRO_ALIGN_CENTER,"DEL");
                                }
                            }
                        } else {
                            /* --- Bulle AUTRE (gauche) --- */
                            if(est_image||est_sticker){
                                int img_bw=(est_sticker)?90:220;
                                int pos_x2=msg_area_x+55;
                                al_draw_filled_rounded_rectangle(pos_x2-6,yy-4,pos_x2+img_bw+6,yy+bh2+4,10,10,COLOR_MSG_IN);
                                ALLEGRO_BITMAP* bmp_a=al_load_bitmap(historique[i].texte+5);
                                if(bmp_a){draw_image_fit(bmp_a,pos_x2,yy,img_bw,bh2);al_destroy_bitmap(bmp_a);}
                                else al_draw_text(font_ui,COLOR_TEXT,pos_x2+10,yy+bh2/2-8,0,est_sticker?"[Sticker]":"[Image]");
                                draw_profile_bubble(msg_area_x+25,yy+bh2/2,avatar_pair,false);
                            } else {
                                al_draw_filled_rounded_rectangle(msg_area_x+50,yy,msg_area_x+50+max_bubble_w,yy+bh2,8,8,COLOR_MSG_IN);
                                al_draw_multiline_text(font,COLOR_TEXT,msg_area_x+62,yy+8,max_bubble_w-20,ligne_h,0,historique[i].texte);
                                draw_profile_bubble(msg_area_x+25,yy+bh2/2,avatar_pair,false);
                            }
                        }
                        /* Heure + indicateur */
                        al_draw_text(font_ui,COL_TEXT_LIGHT,
                            historique[i].est_moi?W-155:msg_area_x+52,
                            yy+bh2+5,0,historique[i].heure);
                        yy+=bh2+28;
                    }
                    /* Rebecca écrit... */
                    if(bulle_ia.en_train_decrire){
                        if(al_get_time()<bulle_ia.temps_fin_ecriture){
                            if(yy+36<MSG_ZONE_BOT){
                                al_draw_filled_rounded_rectangle(msg_area_x+50,yy,msg_area_x+260,yy+34,8,8,COLOR_MSG_IN);
                                al_draw_text(font,COLOR_TEXT,msg_area_x+62,yy+8,0,"Rebecca ecrit...");
                                draw_profile_bubble(msg_area_x+25,yy+17,img_ia,false);
                            }
                        } else {
                            if(nb_messages<100){char t_buf[10];obtenir_temps_str(t_buf);historique[nb_messages].est_moi=false;strcpy(historique[nb_messages].texte,bulle_ia.reponse_future);strcpy(historique[nb_messages++].heure,t_buf);chat_page_index=(nb_messages-1)/MAX_MSG_PAGE;}
                            bulle_ia.en_train_decrire=false;
                            if(notif_sound)al_play_sample(notif_sound,1.0,0.0,1.0,ALLEGRO_PLAYMODE_ONCE,NULL);
                        }
                    }
                    /* Pagination */
                    {
                        int pag_y=H-183;
                        al_draw_filled_rectangle(SIDEBAR_W,pag_y,W,pag_y+22,al_map_rgba(20,30,45,200));
                        if(max_pages>1){
                            /* Bouton < */
                            al_draw_filled_rounded_rectangle(SIDEBAR_W+6,pag_y+2,SIDEBAR_W+50,pag_y+20,5,5,al_map_rgba(80,80,80,220));
                            al_draw_text(font_ui,COL_WHITE,SIDEBAR_W+28,pag_y+3,ALLEGRO_ALIGN_CENTER,"<");
                            /* Indicateur */
                            al_draw_textf(font_ui,COLOR_TEXT,W/2,pag_y+3,ALLEGRO_ALIGN_CENTER,"Page %d / %d",chat_page_index+1,max_pages);
                            /* Bouton > */
                            al_draw_filled_rounded_rectangle(W-52,pag_y+2,W-6,pag_y+20,5,5,al_map_rgba(80,80,80,220));
                            al_draw_text(font_ui,COL_WHITE,W-29,pag_y+3,ALLEGRO_ALIGN_CENTER,">");
                        } else {
                            al_draw_textf(font_ui,al_map_rgba(120,130,150,180),W/2,pag_y+3,ALLEGRO_ALIGN_CENTER,"%d message(s)",nb_messages);
                        }
                    }
                }

                /* --- Barre de saisie + emoji + sticker + image --- */
                {
                    int bar_y=H-160;
                    al_draw_filled_rectangle(SIDEBAR_W,bar_y,W,H-104,al_map_rgba(25,35,50,240));
                    al_draw_line(SIDEBAR_W,bar_y,W,bar_y,al_map_rgba(60,80,100,180),1);

                    /* 3 boutons à droite: emoji(46px) + sticker(46px) + image(46px) + gaps */
                    int btn_w=44, btn_gap=4;
                    int btn3_x=W-btn_w-6;                   /* bouton image  */
                    int btn2_x=btn3_x-btn_w-btn_gap;        /* bouton sticker */
                    int btn1_x=btn2_x-btn_w-btn_gap;        /* bouton emoji  */
                    int field_x=SIDEBAR_W+8;
                    int field_w=btn1_x-field_x-btn_gap;

                    /* Champ texte */
                    al_draw_filled_rounded_rectangle(field_x,bar_y+8,field_x+field_w,bar_y+48,8,8,al_map_rgba(45,60,80,240));
                    al_draw_rounded_rectangle(field_x,bar_y+8,field_x+field_w,bar_y+48,8,8,
                        al_map_rgba(80,110,140,200),(focus_champ==5)?2:1);
                    if(strlen(input_chat)==0&&focus_champ!=5)
                        al_draw_text(font_ui,al_map_rgb(90,105,120),field_x+12,bar_y+20,0,"Message...");
                    else{
                        al_draw_multiline_text(font,COLOR_TEXT,field_x+12,bar_y+14,field_w-24,18,0,input_chat);
                        if(focus_champ==5) draw_cursor(field_x+12+al_get_text_width(font,input_chat),bar_y+15,22);
                    }

                    /* --- Bouton Emoji --- */
                    ALLEGRO_MOUSE_STATE mse_b; al_get_mouse_state(&mse_b);
                    bool e1h=(mse_b.x>btn1_x&&mse_b.x<btn1_x+btn_w&&mse_b.y>bar_y+8&&mse_b.y<bar_y+48);
                    al_draw_filled_rounded_rectangle(btn1_x,bar_y+8,btn1_x+btn_w,bar_y+48,8,8,
                        e1h?al_map_rgba(251,188,5,220):al_map_rgba(40,55,75,230));
                    al_draw_text(font_big,e1h?COL_TEXT_DARK:G_YELLOW,btn1_x+btn_w/2,bar_y+10,ALLEGRO_ALIGN_CENTER,":)");

                    /* --- Bouton Sticker --- */
                    bool e2h=(mse_b.x>btn2_x&&mse_b.x<btn2_x+btn_w&&mse_b.y>bar_y+8&&mse_b.y<bar_y+48);
                    al_draw_filled_rounded_rectangle(btn2_x,bar_y+8,btn2_x+btn_w,bar_y+48,8,8,
                        e2h?al_map_rgba(52,168,83,220):al_map_rgba(40,55,75,230));
                    /* Afficher miniature du 1er sticker ou texte */
                    if(nb_stickers>0&&stickers[0]){
                        draw_image_fit(stickers[0],btn2_x+4,bar_y+10,btn_w-8,34);
                    } else {
                        al_draw_text(font_ui,e2h?COL_WHITE:G_GREEN,btn2_x+btn_w/2,bar_y+22,ALLEGRO_ALIGN_CENTER,"Stk");
                    }

                    /* --- Bouton Image --- */
                    bool e3h=(mse_b.x>btn3_x&&mse_b.x<btn3_x+btn_w&&mse_b.y>bar_y+8&&mse_b.y<bar_y+48);
                    al_draw_filled_rounded_rectangle(btn3_x,bar_y+8,btn3_x+btn_w,bar_y+48,8,8,
                        e3h?al_map_rgba(66,133,244,220):al_map_rgba(40,55,75,230));
                    al_draw_text(font_big,e3h?COL_WHITE:COL_LIGHT_BLUE,btn3_x+btn_w/2,bar_y+10,ALLEGRO_ALIGN_CENTER,"[]");
                    al_draw_text(font_ui, e3h?COL_WHITE:COL_LIGHT_BLUE,btn3_x+btn_w/2,bar_y+32,ALLEGRO_ALIGN_CENTER,"img");

                    /* --- Panel Emoji --- */
                    if(emoji_panel_ouvert&&!sticker_panel_ouvert){
                        int ep_x=SIDEBAR_W+8,ep_y=bar_y-148,ep_w=W-SIDEBAR_W-16;
                        al_draw_filled_rounded_rectangle(ep_x,ep_y,ep_x+ep_w,ep_y+142,10,10,al_map_rgba(25,35,55,248));
                        al_draw_rounded_rectangle(ep_x,ep_y,ep_x+ep_w,ep_y+142,10,10,al_map_rgba(80,110,150,200),1);
                        al_draw_text(font_ui,COL_TEXT_LIGHT,ep_x+10,ep_y+7,0,"Emojis rapides — cliquer pour inserer:");
                        const char* emojis[]={":-) ",":D ",":-P",":-( ",";-) ",":o ",":-|","<3 ","^_^","xD ",
                                              "o_O","T_T","B-)",":-*","zzz","(y) ","!! ","?? ","...","   "};
                        int cols=10, esz=(ep_w-16)/cols;
                        int ei2;
                        for(ei2=0;ei2<20;ei2++){
                            int ec=ei2%cols, er=ei2/cols;
                            int bx2=ep_x+8+ec*esz, by2=ep_y+26+er*52;
                            ALLEGRO_MOUSE_STATE ms2; al_get_mouse_state(&ms2);
                            bool eh2=(ms2.x>bx2&&ms2.x<bx2+esz-2&&ms2.y>by2&&ms2.y<by2+46);
                            al_draw_filled_rounded_rectangle(bx2,by2,bx2+esz-2,by2+46,6,6,
                                eh2?al_map_rgba(66,133,244,180):al_map_rgba(40,55,80,200));
                            al_draw_text(font_ui,COL_WHITE,bx2+(esz-2)/2,by2+15,ALLEGRO_ALIGN_CENTER,emojis[ei2]);
                        }
                    }

                    /* --- Panel Sticker --- */
                    if(sticker_panel_ouvert&&!emoji_panel_ouvert){
                        int sp_x=SIDEBAR_W+8,sp_y=bar_y-210,sp_w=W-SIDEBAR_W-16,sp_h=204;
                        al_draw_filled_rounded_rectangle(sp_x,sp_y,sp_x+sp_w,sp_y+sp_h,10,10,al_map_rgba(20,30,50,248));
                        al_draw_rounded_rectangle(sp_x,sp_y,sp_x+sp_w,sp_y+sp_h,10,10,G_GREEN,1);
                        al_draw_text(font_ui,G_GREEN,sp_x+10,sp_y+7,0,"Stickers — cliquer pour envoyer:");
                        if(nb_stickers==0){
                            al_draw_text(font_ui,COL_TEXT_LIGHT,sp_x+sp_w/2,sp_y+sp_h/2-8,ALLEGRO_ALIGN_CENTER,
                                "Aucun sticker. Placez des images");
                            al_draw_text(font_ui,COL_TEXT_LIGHT,sp_x+sp_w/2,sp_y+sp_h/2+10,ALLEGRO_ALIGN_CENTER,
                                "dans le dossier stikers/");
                        } else {
                            int stk_sz=80, stk_cols=(sp_w-12)/stk_sz;
                            int si4;
                            for(si4=0;si4<nb_stickers;si4++){
                                int sc=si4%stk_cols, sr=si4/stk_cols;
                                int sx2=sp_x+6+sc*stk_sz, sy2=sp_y+26+sr*stk_sz;
                                if(sy2+stk_sz>sp_y+sp_h) break;
                                ALLEGRO_MOUSE_STATE ms3; al_get_mouse_state(&ms3);
                                bool sh=(ms3.x>sx2&&ms3.x<sx2+stk_sz-4&&ms3.y>sy2&&ms3.y<sy2+stk_sz-4);
                                al_draw_filled_rounded_rectangle(sx2,sy2,sx2+stk_sz-4,sy2+stk_sz-4,8,8,
                                    sh?al_map_rgba(52,168,83,180):al_map_rgba(35,50,70,200));
                                if(stickers[si4]){
                                    draw_image_fit(stickers[si4],sx2+4,sy2+4,stk_sz-12,stk_sz-12);
                                }
                            }
                        }
                    }
                }
                draw_bottom_nav();
            } break;

            case PAGE_JEUX:
                if(!a_reserve){
                    al_draw_filled_rectangle(0,0,W,H,al_map_rgb(10,15,40));
                    if(bg_jeux_main) draw_background_preserve_aspect(bg_jeux_main,W,H);
                    al_draw_filled_rectangle(0,0,W,H,al_map_rgba(0,0,0,160));
                    float tx=W/2,ty=H/2;
                    al_draw_filled_triangle(tx,ty-60,tx-70,ty+50,tx+70,ty+50,G_RED);
                    al_draw_filled_triangle(tx,ty-45,tx-55,ty+40,tx+55,ty+40,COL_WHITE);
                    al_draw_filled_rectangle(tx-5,ty-15,tx+5,ty+15,G_RED);
                    al_draw_filled_circle(tx,ty+25,6,G_RED);
                    al_draw_text(font_big,COL_WHITE,W/2,ty+80,1,"ACCES REFUSE");
                    al_draw_text(font,COL_WHITE,W/2,ty+120,1,"Faites une reservation pour jouer !");
                } else if(jeu_selectionne!=-1){
                    if(jeu_selectionne==1&&bg_snake_game) draw_background_preserve_aspect(bg_snake_game,W,H);
                    else if(jeu_selectionne==0&&bg_tetris_game) draw_background_preserve_aspect(bg_tetris_game,W,H);
                    else if(bg_games[jeu_selectionne]) draw_background_preserve_aspect(bg_games[jeu_selectionne],W,H);
                    al_draw_filled_rectangle(0,0,W,H,al_map_rgba(0,0,0,120));
                    if(game_over){
                        al_draw_filled_rounded_rectangle(W/2-260,H/2-90,W/2+260,H/2+90,15,15,al_map_rgba(0,0,0,210));
                        al_draw_text(font_big,G_RED,W/2,H/2-70,ALLEGRO_ALIGN_CENTER,"GAME OVER !");
                        if(jeu_selectionne==1) al_draw_textf(font,COL_WHITE,W/2,H/2-25,ALLEGRO_ALIGN_CENTER,"Score : %d   |   Record : %d",snake_score,snake_highscore);
                        else if(jeu_selectionne==0) al_draw_textf(font,COL_WHITE,W/2,H/2-25,ALLEGRO_ALIGN_CENTER,"Score : %d   |   Record : %d",tetris_score,tetris_highscore);
                        al_draw_text(font,COL_WHITE,W/2,H/2+20,ALLEGRO_ALIGN_CENTER,"Rejouer ? (O/N)");
                    } else if(jeu_selectionne==1){
                        /* ---- Mise à jour Snake ---- */
                        double now_s=al_get_time();
                        if(now_s-last_snake_update>snake_speed){
                            last_snake_update=now_s; /* reset AVANT tout pour éviter double-tick */
                            /* Déplacer le corps */
                            int s;
                            for(s=snake_len-1;s>0;s--){snake_x[s]=snake_x[s-1];snake_y[s]=snake_y[s-1];}
                            /* Déplacer la tête */
                            if(snake_dir==0)snake_y[0]--;
                            if(snake_dir==1)snake_x[0]++;
                            if(snake_dir==2)snake_y[0]++;
                            if(snake_dir==3)snake_x[0]--;
                            /* Collision murs */
                            if(snake_x[0]<1||snake_x[0]>(W/20)-2||snake_y[0]<4||snake_y[0]>(H/20)-6)
                                game_over=true;
                            /* Collision corps */
                            if(!game_over)
                                for(s=1;s<snake_len;s++)
                                    if(snake_x[0]==snake_x[s]&&snake_y[0]==snake_y[s]){game_over=true;break;}
                            /* Manger la pomme */
                            if(!game_over&&snake_x[0]==apple_x&&snake_y[0]==apple_y){
                                snake_len++;
                                snake_score+=5;
                                if(snake_score>snake_highscore){snake_highscore=snake_score;sauvegarder_highscores();}
                                /* Nouvelle pomme */
                                apple_x=2+rand()%((W/20)-4);
                                apple_y=5+rand()%((H/20)-10);
                                /* Changement de niveau tous les SNAKE_SCORE_PAR_NIVEAU pts */
                                int new_level=(snake_score/SNAKE_SCORE_PAR_NIVEAU)+1;
                                if(new_level!=snake_level){
                                    snake_level=new_level;
                                    /* Accélération très douce, plancher garanti */
                                    snake_speed=fmax(SNAKE_SPEED_MIN,0.15f-((snake_level-1)*SNAKE_SPEED_STEP));
                                }
                            }
                        }
                        /* ---- Dessin Snake ---- */
                        al_draw_rectangle(15,75,W-15,H-115,COL_WHITE,3);
                        al_draw_filled_rounded_rectangle(15,20,340,65,8,8,al_map_rgba(0,0,0,160));
                        al_draw_textf(font_ui,COL_WHITE,25,28,0,"Score: %d  Niv: %d  Record: %d",snake_score,snake_level,snake_highscore);
                        al_draw_textf(font_ui,G_YELLOW,25,46,0,"Prochain niveau a: %d pts",((snake_level)*SNAKE_SCORE_PAR_NIVEAU));
                        al_draw_filled_rectangle(apple_x*20,apple_y*20,apple_x*20+18,apple_y*20+18,G_RED);
                        {int s;for(s=0;s<snake_len;s++){
                            ALLEGRO_COLOR sc=(s==0)?al_map_rgb(0,220,50):G_GREEN;
                            al_draw_filled_rectangle(snake_x[s]*20,snake_y[s]*20,snake_x[s]*20+18,snake_y[s]*20+18,sc);
                        }}
                    } else if(jeu_selectionne==0){
                        /* ---- Mise à jour Tetris ---- */
                        double now_t=al_get_time();
                        if(now_t-last_tetris_update>tetris_speed){
                            last_tetris_update=now_t; /* reset AVANT tout */
                            if(!collision(px,py+1)){
                                py++;
                            } else {
                                if(py<=0){
                                    game_over=true;
                                } else {
                                    /* Fixer la pièce */
                                    int i,j;
                                    for(i=0;i<4;i++)
                                        for(j=0;j<4;j++)
                                            if(piece_actuelle[i][j])
                                                grille_tetris[py+i][px+j]=1;
                                    /* Effacer les lignes complètes */
                                    for(i=T_H-1;i>=0;i--){
                                        int pl=1;
                                        for(j=0;j<T_W;j++) if(!grille_tetris[i][j]){pl=0;break;}
                                        if(pl){
                                            tetris_score+=10;
                                            if(tetris_score>tetris_highscore){tetris_highscore=tetris_score;sauvegarder_highscores();}
                                            /* Descendre toutes les lignes au-dessus */
                                            int k2,l;
                                            for(k2=i;k2>0;k2--)
                                                for(l=0;l<T_W;l++)
                                                    grille_tetris[k2][l]=grille_tetris[k2-1][l];
                                            for(l=0;l<T_W;l++) grille_tetris[0][l]=0;
                                            i++; /* re-vérifier la même ligne */
                                        }
                                    }
                                    /* Changement de niveau tous les TETRIS_SCORE_PAR_NIVEAU pts */
                                    int new_level_t=(tetris_score/TETRIS_SCORE_PAR_NIVEAU)+1;
                                    if(new_level_t!=tetris_level){
                                        tetris_level=new_level_t;
                                        tetris_speed=fmax(TETRIS_SPEED_MIN,0.6f-((tetris_level-1)*TETRIS_SPEED_STEP));
                                    }
                                    nouveau_tetris();
                                }
                            }
                        }
                        /* ---- Dessin Tetris ---- */
                        int ox=W/2-150,oy=100;
                        al_draw_rectangle(ox,oy,ox+300,oy+600,COL_WHITE,2);
                        al_draw_filled_rounded_rectangle(ox+320,oy,ox+580,oy+210,10,10,al_map_rgba(0,0,0,160));
                        al_draw_text(font_ui,COL_WHITE,ox+330,oy+10,0,"SCORE");
                        al_draw_textf(font_big,G_YELLOW,ox+330,oy+28,0,"%d",tetris_score);
                        al_draw_text(font_ui,COL_WHITE,ox+330,oy+75,0,"RECORD");
                        al_draw_textf(font,G_GREEN,ox+330,oy+93,0,"%d",tetris_highscore);
                        al_draw_text(font_ui,COL_WHITE,ox+330,oy+130,0,"NIVEAU");
                        al_draw_textf(font_big,COL_WHITE,ox+330,oy+148,0,"%d",tetris_level);
                        al_draw_textf(font_ui,al_map_rgb(180,180,180),ox+330,oy+192,0,"Prochain: %d",((tetris_level)*TETRIS_SCORE_PAR_NIVEAU));
                        {int i,j;
                        for(i=0;i<T_H;i++) for(j=0;j<T_W;j++) if(grille_tetris[i][j]){
                            ALLEGRO_COLOR tc=al_map_rgb(60+j*18,80,200-i*8);
                            al_draw_filled_rectangle(ox+j*30,oy+i*30,ox+j*30+28,oy+i*30+28,tc);
                            al_draw_rectangle(ox+j*30,oy+i*30,ox+j*30+28,oy+i*30+28,al_map_rgba(255,255,255,60),1);
                        }
                        for(i=0;i<4;i++) for(j=0;j<4;j++) if(piece_actuelle[i][j]){
                            al_draw_filled_rectangle(ox+(px+j)*30,oy+(py+i)*30,ox+(px+j)*30+28,oy+(py+i)*30+28,G_YELLOW);
                            al_draw_rectangle(ox+(px+j)*30,oy+(py+i)*30,ox+(px+j)*30+28,oy+(py+i)*30+28,al_map_rgba(255,255,255,80),1);
                        }}
                    } else if(jeu_selectionne==5){
                        /* ===== TOURISME: L'AVENTURE AFRICAINE ===== */
                        if(mode_selection){
                            /* ======================================================
                               ECRAN DE SELECTION - IMAGE PLEIN ECRAN SCROLLABLE
                               L'image occupe toute la HAUTEUR de la fenêtre.
                               Si elle est plus large que W, on la fait défiler
                               horizontalement avec la souris (ou flèches).
                               ====================================================== */
                            al_draw_filled_rectangle(0,0,W,H,al_map_rgb(5,5,15));

                            /* Calcul: scale pour que hauteur = H entier */
                            int iw_s=1,ih_s=1;
                            float sc_s=1.0f;
                            if(img_select_screen){
                                iw_s=al_get_bitmap_width(img_select_screen);
                                ih_s=al_get_bitmap_height(img_select_screen);
                                sc_s=(float)H/ih_s; /* hauteur plein écran */
                            }
                            int img_w=(int)(iw_s*sc_s);
                            int img_h=H;

                            /* Scroll horizontal: centré par défaut, limité aux bords */
                            float sel_scroll_x=sel_scroll_kbd; /* utilise la globale */
                            /* L'image peut dépasser W: on limite le scroll */
                            float max_scroll=(img_w>W)?(float)(img_w-W):0.0f;
                            if(sel_scroll_x<0){sel_scroll_x=0;sel_scroll_kbd=0;}
                            if(sel_scroll_x>max_scroll){sel_scroll_x=max_scroll;sel_scroll_kbd=max_scroll;}
                            /* Centrer si l'image est plus petite que W */
                            int img_x=(img_w<W)?(W-img_w)/2:-(int)sel_scroll_x;
                            int img_y=0;

                            /* Dessin de l'image */
                            if(img_select_screen){
                                al_draw_scaled_bitmap(img_select_screen,
                                    0,0,iw_s,ih_s,
                                    img_x,img_y,img_w,img_h,0);
                                /* Voile très léger */
                                al_draw_filled_rectangle(0,0,W,H,al_map_rgba(0,0,0,25));
                            } else {
                                al_draw_text(font_big,G_YELLOW,W/2,40,ALLEGRO_ALIGN_CENTER,
                                    "TOURISME: L'AVENTURE AFRICAINE");
                                al_draw_text(font_ui,COL_LIGHT_BLUE,W/2,90,ALLEGRO_ALIGN_CENTER,
                                    "Choisissez votre voyageur !");
                            }

                            /* Flèches de navigation si l'image dépasse */
                            if(img_w>W){
                                /* Flèche gauche */
                                if(sel_scroll_x>0){
                                    al_draw_filled_rounded_rectangle(4,H/2-35,46,H/2+35,8,8,
                                        al_map_rgba(0,0,0,180));
                                    al_draw_text(font_big,COL_WHITE,25,H/2-18,
                                        ALLEGRO_ALIGN_CENTER,"<");
                                }
                                /* Flèche droite */
                                if(sel_scroll_x<max_scroll){
                                    al_draw_filled_rounded_rectangle(W-46,H/2-35,W-4,H/2+35,8,8,
                                        al_map_rgba(0,0,0,180));
                                    al_draw_text(font_big,COL_WHITE,W-25,H/2-18,
                                        ALLEGRO_ALIGN_CENTER,">");
                                }
                                /* Barre de progression scroll */
                                float prog=(max_scroll>0)?sel_scroll_x/max_scroll:0;
                                al_draw_filled_rounded_rectangle(50,H-12,W-50,H-4,4,4,
                                    al_map_rgba(255,255,255,40));
                                al_draw_filled_rounded_rectangle(50,H-12,
                                    50+(int)((W-100)*prog),H-4,4,4,
                                    al_map_rgba(0,200,80,180));
                            }

                            /* === ZONES CLIQUABLES ET EFFETS === */
                            ALLEGRO_MOUSE_STATE ms_sel; al_get_mouse_state(&ms_sel);
                            double t_sel=al_get_time();
                            int p2;
                            int survol_idx=-1; /* index du personnage survolé */

                            for(p2=0;p2<NB_PERSOS;p2++){
                                /* Coords pixels sur l'image affichée */
                                int zx=img_x+(int)(sel_zones[p2].nx*img_w);
                                int zy=img_y+(int)(sel_zones[p2].ny*img_h);
                                int zw=(int)(sel_zones[p2].nw*img_w);
                                int zh=(int)(sel_zones[p2].nh*img_h);
                                /* Ne dessiner que si visible à l'écran */
                                if(zx+zw<0||zx>W) continue;
                                bool survol=(ms_sel.x>zx&&ms_sel.x<zx+zw&&
                                             ms_sel.y>zy&&ms_sel.y<zy+zh);
                                bool selec=(perso_selectionne==p2);
                                if(survol) survol_idx=p2;

                                if(selec){
                                    /* Halo vert pulsant */
                                    float pulse=(float)(sin(t_sel*6.0)*0.5+0.5);
                                    int glow=(int)(10+pulse*10);
                                    al_draw_filled_rounded_rectangle(
                                        zx-glow,zy-glow,zx+zw+glow,zy+zh+glow,
                                        12,12,al_map_rgba(50,255,100,(int)(60+pulse*100)));
                                    al_draw_rounded_rectangle(zx-5,zy-5,zx+zw+5,zy+zh+5,
                                        10,10,G_GREEN,4);
                                    /* Coins lumineux */
                                    al_draw_filled_circle(zx,zy,6,G_YELLOW);
                                    al_draw_filled_circle(zx+zw,zy,6,G_YELLOW);
                                    al_draw_filled_circle(zx,zy+zh,6,G_YELLOW);
                                    al_draw_filled_circle(zx+zw,zy+zh,6,G_YELLOW);
                                    /* Particules orbitales */
                                    int pk;
                                    for(pk=0;pk<8;pk++){
                                        float pa=(float)(t_sel*2.5+pk*(3.14159*2.0/8));
                                        float pr=28.0f+(float)(pulse*10);
                                        int pxc=zx+zw/2+(int)(cos(pa)*(zw/2+pr));
                                        int pyc=zy+zh/2+(int)(sin(pa)*(zh/2+pr)*0.5f);
                                        float sz=3.0f+(float)(pulse*2);
                                        al_draw_filled_circle(pxc,pyc,(int)sz,
                                            al_map_rgba(255,220,0,(int)(180+pulse*75)));
                                    }
                                    /* Bandeau nom en bas */
                                    al_draw_filled_rounded_rectangle(zx,zy+zh-26,zx+zw,zy+zh,
                                        0,0,al_map_rgba(0,160,70,230));
                                    al_draw_text(font,COL_WHITE,zx+zw/2,zy+zh-22,
                                        ALLEGRO_ALIGN_CENTER,noms_persos[p2]);
                                } else if(survol){
                                    /* Bordure bleue lumineuse */
                                    float hp=(float)(sin(t_sel*8.0)*0.5+0.5);
                                    al_draw_filled_rounded_rectangle(zx-4,zy-4,zx+zw+4,zy+zh+4,
                                        8,8,al_map_rgba(66,133,244,(int)(50+hp*60)));
                                    al_draw_rounded_rectangle(zx-4,zy-4,zx+zw+4,zy+zh+4,
                                        8,8,al_map_rgb(100,180,255),3);
                                    /* Bandeau nom */
                                    al_draw_filled_rounded_rectangle(zx,zy+zh-24,zx+zw,zy+zh,
                                        0,0,al_map_rgba(0,60,200,220));
                                    al_draw_text(font,COL_WHITE,zx+zw/2,zy+zh-20,
                                        ALLEGRO_ALIGN_CENTER,noms_persos[p2]);
                                }
                            }

                            /* === PREVIEW GRAND FORMAT au survol - près du curseur === */
                            if(survol_idx>=0 && survol_idx!=perso_selectionne){
                                ALLEGRO_MOUSE_STATE ms_pr; al_get_mouse_state(&ms_pr);
                                int pw=200,ph=240;
                                /* Positionner la preview pour rester dans l'écran */
                                int px_prev=ms_pr.x+20;
                                int py_prev=ms_pr.y-ph/2;
                                if(px_prev+pw>W-4) px_prev=ms_pr.x-pw-20;
                                if(py_prev<4) py_prev=4;
                                if(py_prev+ph>H-4) py_prev=H-ph-4;

                                /* Fond + bordure */
                                al_draw_filled_rounded_rectangle(px_prev-4,py_prev-4,
                                    px_prev+pw+4,py_prev+ph+4,12,12,
                                    al_map_rgba(0,0,0,240));
                                al_draw_rounded_rectangle(px_prev-4,py_prev-4,
                                    px_prev+pw+4,py_prev+ph+4,12,12,
                                    al_map_rgb(100,180,255),2);

                                /* Extraire la zone de l'image originale */
                                if(img_select_screen){
                                    float src_x=sel_zones[survol_idx].nx*iw_s;
                                    float src_y=sel_zones[survol_idx].ny*ih_s;
                                    float src_w=sel_zones[survol_idx].nw*iw_s;
                                    float src_h=sel_zones[survol_idx].nh*ih_s;
                                    al_draw_scaled_bitmap(img_select_screen,
                                        src_x,src_y,src_w,src_h,
                                        px_prev,py_prev,pw,ph-36,0);
                                }
                                /* Bandeau nom */
                                al_draw_filled_rounded_rectangle(px_prev,py_prev+ph-36,
                                    px_prev+pw,py_prev+ph,0,12,al_map_rgba(0,60,200,230));
                                al_draw_text(font,COL_WHITE,px_prev+pw/2,py_prev+ph-30,
                                    ALLEGRO_ALIGN_CENTER,noms_persos[survol_idx]);
                                al_draw_text(font_ui,al_map_rgb(150,210,255),
                                    px_prev+pw/2,py_prev+ph-12,
                                    ALLEGRO_ALIGN_CENTER,"Cliquer pour choisir");
                            }

                            /* === BOUTON COMMENCER === */
                            if(perso_selectionne>=0){
                                float bp=(float)(sin(t_sel*4.0)*0.5+0.5);
                                int bw_btn=380,bh_btn=52;
                                int bpx=W/2-bw_btn/2,bpy=H-bh_btn-8;
                                /* Halo */
                                al_draw_filled_rounded_rectangle(
                                    bpx-(int)(bp*6),bpy-(int)(bp*3),
                                    bpx+bw_btn+(int)(bp*6),bpy+bh_btn+(int)(bp*3),
                                    16,16,al_map_rgba(0,220,80,(int)(50+bp*80)));
                                /* Bouton */
                                al_draw_filled_rounded_rectangle(bpx,bpy,
                                    bpx+bw_btn,bpy+bh_btn,14,14,
                                    al_map_rgba(0,180,60,245));
                                al_draw_rounded_rectangle(bpx,bpy,
                                    bpx+bw_btn,bpy+bh_btn,14,14,G_GREEN,2);
                                al_draw_textf(font_big,COL_WHITE,
                                    bpx+bw_btn/2,bpy+10,ALLEGRO_ALIGN_CENTER,
                                    "PARTIR avec %s",noms_persos[perso_selectionne]);
                                /* Clic */
                                ALLEGRO_MOUSE_STATE ms2; al_get_mouse_state(&ms2);
                                if(ms2.buttons&1&&ms2.x>bpx&&ms2.x<bpx+bw_btn&&
                                   ms2.y>bpy&&ms2.y<bpy+bh_btn){
                                    mode_selection=false;lieu_actuel=LIEU_MENU;
                                    rpg_pv=100;rpg_pv_max=100;
                                    rpg_argent=500;rpg_xp=0;
                                    sel_scroll_kbd=0;
                                }

                            } else {
                                /* Pas encore de sélection: message discret */
                                al_draw_filled_rounded_rectangle(W/2-240,H-44,W/2+240,H-8,
                                    10,10,al_map_rgba(0,0,0,200));
                                al_draw_text(font,COL_TEXT_LIGHT,W/2,H-32,
                                    ALLEGRO_ALIGN_CENTER,
                                    "Cliquez sur un voyageur pour le selectionner");
                            }

                            /* === PANNEAU DU PERSONNAGE SELECTIONNE (sous l'image) === */
                            if(perso_selectionne>=0){
                                /* Bande en bas de l'écran avec photo + stats */
                                int panel_h=130;
                                int panel_y=H-panel_h-(perso_selectionne>=0?60:0)-8;
                                /* On le place au-dessus du bouton commencer */
                                panel_y=H-panel_h-70;
                                al_draw_filled_rounded_rectangle(W/2-350,panel_y,
                                    W/2+350,panel_y+panel_h,14,14,al_map_rgba(0,0,0,230));
                                al_draw_rounded_rectangle(W/2-350,panel_y,
                                    W/2+350,panel_y+panel_h,14,14,G_GREEN,2);

                                /* Photo grand format extraite de l'image */
                                int face_sz=110;
                                int face_x=W/2-340,face_y=panel_y+10;
                                if(img_select_screen){
                                    float sx_f=sel_zones[perso_selectionne].nx*iw_s;
                                    float sy_f=sel_zones[perso_selectionne].ny*ih_s;
                                    float sw_f=sel_zones[perso_selectionne].nw*iw_s;
                                    float sh_f=sel_zones[perso_selectionne].nh*ih_s;
                                    al_draw_filled_rounded_rectangle(face_x-2,face_y-2,
                                        face_x+face_sz+2,face_y+face_sz+2,8,8,G_GREEN);
                                    al_draw_scaled_bitmap(img_select_screen,
                                        sx_f,sy_f,sw_f,sh_f,
                                        face_x,face_y,face_sz,face_sz,0);
                                }
                                /* Nom + infos */
                                int info_x=face_x+face_sz+20;
                                al_draw_textf(font_big,G_YELLOW,info_x,panel_y+8,0,
                                    "%s",noms_persos[perso_selectionne]);
                                al_draw_text(font_ui,al_map_rgb(180,220,255),info_x,panel_y+46,0,
                                    "Voyageur selectionne");
                                al_draw_textf(font_ui,G_GREEN,info_x,panel_y+66,0,
                                    "PV: %d  Argent: %d FCFA  XP: %d",
                                    rpg_pv_max,rpg_argent,rpg_xp);
                                al_draw_text(font_ui,COL_LIGHT_BLUE,info_x,panel_y+86,0,
                                    "Pret a explorer l'Afrique !");
                                /* Petit index */
                                al_draw_textf(font_ui,COL_TEXT_LIGHT,
                                    W/2+200,panel_y+panel_h-22,0,
                                    "Voyageur %d/%d",perso_selectionne+1,NB_PERSOS);
                            }

                            /* === CLIC FLECHES DE NAVIGATION === */
                            ALLEGRO_MOUSE_STATE ms_nav; al_get_mouse_state(&ms_nav);
                            if(ms_nav.buttons&1&&img_w>W){
                                if(ms_nav.x<50&&ms_nav.y>H/2-40&&ms_nav.y<H/2+40)
                                    sel_scroll_kbd-=80.0f;
                                if(ms_nav.x>W-50&&ms_nav.y>H/2-40&&ms_nav.y<H/2+40)
                                    sel_scroll_kbd+=80.0f;
                            }
                            /* Scroll automatique: suivre la souris sur les bords */
                            if(img_w>W){
                                if(ms_sel.x<60&&ms_sel.x>0)
                                    sel_scroll_kbd-=2.0f;
                                if(ms_sel.x>W-60&&ms_sel.x<W)
                                    sel_scroll_kbd+=2.0f;
                            }

                            /* === CLIC SELECTION PERSONNAGE === */
                            ALLEGRO_MOUSE_STATE ms3; al_get_mouse_state(&ms3);
                            if(ms3.buttons&1){
                                int pp;
                                for(pp=0;pp<NB_PERSOS;pp++){
                                    int zx=(int)(img_x+sel_zones[pp].nx*img_w);
                                    int zy=(int)(img_y+sel_zones[pp].ny*img_h);
                                    int zw=(int)(sel_zones[pp].nw*img_w);
                                    int zh=(int)(sel_zones[pp].nh*img_h);
                                    if(zx+zw<0||zx>W) continue;
                                    if(ms3.x>zx&&ms3.x<zx+zw&&
                                       ms3.y>zy&&ms3.y<zy+zh){
                                        perso_selectionne=pp;
                                        break;
                                    }
                                }
                            }
                        } else if(lieu_actuel==LIEU_MENU){
                            draw_rpg_worldmap(W,H);
                        } else {
                            float spd=3.0f;
                            if(rpg_move_up)   rpg_py-=spd; if(rpg_move_down)  rpg_py+=spd;
                            if(rpg_move_left) rpg_px-=spd; if(rpg_move_right) rpg_px+=spd;
                            if(rpg_px<20)rpg_px=20;if(rpg_px>W-20)rpg_px=W-20;
                            if(rpg_py<60)rpg_py=60;if(rpg_py>H-120)rpg_py=H-120;
                            if(rpg_move_up||rpg_move_down||rpg_move_left||rpg_move_right)
                                if(al_get_time()-rpg_last_frame>0.2){rpg_frame++;rpg_last_frame=al_get_time();}
                            al_draw_filled_rectangle(0,0,W,H,lieu_bg_col());
                        }
                        switch(lieu_actuel){
                        case LIEU_ECOLE:    draw_lieu_ecole(W,H); break;
                        case LIEU_INGE1:    draw_lieu_inge1(W,H); break;
                        case LIEU_INGE2:    draw_lieu_inge2(W,H); break;
                        case LIEU_MAISON:   draw_lieu_maison(W,H); break;
                        case LIEU_BOUTIQUE: draw_lieu_boutique(W,H); break;
                        case LIEU_KRIBI:    draw_lieu_kribi(W,H); break;
                        case LIEU_YAOUNDE:  draw_lieu_ville(W,H,"YAOUNDE - Cameroun",al_map_rgb(80,80,80)); break;
                        case LIEU_DOUALA:   draw_lieu_ville(W,H,"DOUALA - Cameroun",al_map_rgb(60,70,80)); break;
                        /* Afrique du Nord */
                        case LIEU_CAIRO:    draw_lieu_ville(W,H,"LE CAIRE - Egypte",al_map_rgb(180,140,40)); break;
                        case LIEU_TUNIS:    draw_lieu_ville(W,H,"TUNIS - Tunisie",al_map_rgb(160,120,30)); break;
                        case LIEU_ALGER:    draw_lieu_ville(W,H,"ALGER - Algerie",al_map_rgb(0,80,160)); break;
                        case LIEU_RABAT:    draw_lieu_ville(W,H,"RABAT - Maroc",al_map_rgb(160,30,30)); break;
                        case LIEU_TRIPOLI:  draw_lieu_ville(W,H,"TRIPOLI - Libye",al_map_rgb(0,100,40)); break;
                        case LIEU_KHARTOUM: draw_lieu_ville(W,H,"KHARTOUM - Soudan",al_map_rgb(140,80,10)); break;
                        /* Afrique de l'Ouest */
                        case LIEU_DAKAR:    draw_lieu_ville(W,H,"DAKAR - Senegal",al_map_rgb(0,60,180)); break;
                        case LIEU_ABIDJAN:  draw_lieu_ville(W,H,"ABIDJAN - Cote d'Ivoire",al_map_rgb(220,120,0)); break;
                        case LIEU_ACCRA:    draw_lieu_ville(W,H,"ACCRA - Ghana",al_map_rgb(0,80,40)); break;
                        case LIEU_LAGOS:    draw_lieu_ville(W,H,"LAGOS - Nigeria",al_map_rgb(0,40,0)); break;
                        case LIEU_BAMAKO:   draw_lieu_ville(W,H,"BAMAKO - Mali",al_map_rgb(160,80,20)); break;
                        case LIEU_CONAKRY:  draw_lieu_ville(W,H,"CONAKRY - Guinee",al_map_rgb(200,0,0)); break;
                        case LIEU_OUAGA:    draw_lieu_ville(W,H,"OUAGADOUGOU - Burkina Faso",al_map_rgb(180,30,30)); break;
                        case LIEU_LOME:     draw_lieu_ville(W,H,"LOME - Togo",al_map_rgb(0,60,60)); break;
                        case LIEU_COTONOU:  draw_lieu_ville(W,H,"COTONOU - Benin",al_map_rgb(0,100,50)); break;
                        case LIEU_NIAMEY:   draw_lieu_ville(W,H,"NIAMEY - Niger",al_map_rgb(180,130,20)); break;
                        case LIEU_ABUJA:    draw_lieu_ville(W,H,"ABUJA - Nigeria",al_map_rgb(0,60,80)); break;
                        case LIEU_FREETOWN: draw_lieu_ville(W,H,"FREETOWN - Sierra Leone",al_map_rgb(0,40,160)); break;
                        case LIEU_MONROVIA: draw_lieu_ville(W,H,"MONROVIA - Liberia",al_map_rgb(140,0,0)); break;
                        case LIEU_BANJUL:   draw_lieu_ville(W,H,"BANJUL - Gambie",al_map_rgb(0,80,180)); break;
                        case LIEU_BISSAU:   draw_lieu_ville(W,H,"BISSAU - Guinee-Bissau",al_map_rgb(0,100,20)); break;
                        case LIEU_PRAIA:    draw_lieu_ville(W,H,"PRAIA - Cap-Vert",al_map_rgb(0,80,200)); break;
                        /* Afrique Centrale */
                        case LIEU_BRAZZAVILLE: draw_lieu_ville(W,H,"BRAZZAVILLE - Congo",al_map_rgb(0,40,180)); break;
                        case LIEU_KINSHASA: draw_lieu_ville(W,H,"KINSHASA - RD Congo",al_map_rgb(0,60,140)); break;
                        case LIEU_BANGUI:   draw_lieu_ville(W,H,"BANGUI - Centrafrique",al_map_rgb(60,40,0)); break;
                        case LIEU_NDJAMENA: draw_lieu_ville(W,H,"NDJAMENA - Tchad",al_map_rgb(0,40,100)); break;
                        case LIEU_LIBREVILLE: draw_lieu_ville(W,H,"LIBREVILLE - Gabon",al_map_rgb(0,100,40)); break;
                        case LIEU_MALABO:   draw_lieu_ville(W,H,"MALABO - Guinee Equatoriale",al_map_rgb(0,80,40)); break;
                        case LIEU_SAO_TOME: draw_lieu_ville(W,H,"SAO TOME - Sao Tome et Principe",al_map_rgb(0,120,60)); break;
                        /* Afrique de l'Est */
                        case LIEU_NAIROBI:  draw_lieu_ville(W,H,"NAIROBI - Kenya",al_map_rgb(0,40,20)); break;
                        case LIEU_ADDIS:    draw_lieu_ville(W,H,"ADDIS-ABEBA - Ethiopie",al_map_rgb(0,80,180)); break;
                        case LIEU_DAR_SALAM:draw_lieu_ville(W,H,"DAR ES SALAAM - Tanzanie",al_map_rgb(0,40,80)); break;
                        case LIEU_KAMPALA:  draw_lieu_ville(W,H,"KAMPALA - Ouganda",al_map_rgb(0,60,60)); break;
                        case LIEU_KIGALI:   draw_lieu_ville(W,H,"KIGALI - Rwanda",al_map_rgb(0,40,40)); break;
                        case LIEU_BUJUMBURA:draw_lieu_ville(W,H,"BUJUMBURA - Burundi",al_map_rgb(40,20,80)); break;
                        case LIEU_MOGADISCIO:draw_lieu_ville(W,H,"MOGADISCIO - Somalie",al_map_rgb(80,50,0)); break;
                        case LIEU_DJIBOUTI: draw_lieu_ville(W,H,"DJIBOUTI - Djibouti",al_map_rgb(0,60,180)); break;
                        case LIEU_ASMARA:   draw_lieu_ville(W,H,"ASMARA - Eritree",al_map_rgb(0,40,160)); break;
                        case LIEU_JUBA:     draw_lieu_ville(W,H,"JUBA - Soudan du Sud",al_map_rgb(0,40,10)); break;
                        case LIEU_ANTANANARIVO: draw_lieu_kribi(W,H); break; /* plage similaire */
                        case LIEU_PORT_LOUIS: draw_lieu_kribi(W,H); break;
                        case LIEU_VICTORIA: draw_lieu_kribi(W,H); break;
                        case LIEU_MORONI:   draw_lieu_kribi(W,H); break;
                        /* Afrique Australe */
                        case LIEU_JOHANNESBURG: draw_lieu_ville(W,H,"JOHANNESBURG - Afrique du Sud",al_map_rgb(0,80,160)); break;
                        case LIEU_LUANDA:   draw_lieu_ville(W,H,"LUANDA - Angola",al_map_rgb(160,0,0)); break;
                        case LIEU_LUSAKA:   draw_lieu_ville(W,H,"LUSAKA - Zambie",al_map_rgb(160,80,0)); break;
                        case LIEU_HARARE:   draw_lieu_ville(W,H,"HARARE - Zimbabwe",al_map_rgb(0,80,0)); break;
                        case LIEU_GABORONE: draw_lieu_ville(W,H,"GABORONE - Botswana",al_map_rgb(0,60,160)); break;
                        case LIEU_WINDHOEK: draw_lieu_ville(W,H,"WINDHOEK - Namibie",al_map_rgb(120,100,30)); break;
                        case LIEU_MASERU:   draw_lieu_ville(W,H,"MASERU - Lesotho",al_map_rgb(0,20,80)); break;
                        case LIEU_MBABANE:  draw_lieu_ville(W,H,"MBABANE - Eswatini",al_map_rgb(0,60,20)); break;
                        case LIEU_MAPUTO:   draw_lieu_ville(W,H,"MAPUTO - Mozambique",al_map_rgb(120,40,0)); break;
                        case LIEU_LILONGWE: draw_lieu_ville(W,H,"LILONGWE - Malawi",al_map_rgb(40,80,0)); break;
                        case LIEU_DODOMA:   draw_lieu_ville(W,H,"DODOMA - Tanzanie",al_map_rgb(40,70,40)); break;
                        case LIEU_PORTO_NOVO: draw_lieu_ville(W,H,"PORTO-NOVO - Benin",al_map_rgb(0,40,80)); break;
                        default: break;
                        }
                        /* Personnage joueur (masque dans les salles de classe) */
                        if(lieu_actuel!=LIEU_INGE1&&lieu_actuel!=LIEU_INGE2)
                            draw_perso_rpg((int)rpg_px,(int)rpg_py,perso_selectionne,rpg_frame);
                        /* HUD */
                        al_draw_filled_rounded_rectangle(10,10,260,90,8,8,al_map_rgba(0,0,0,180));
                        al_draw_filled_rectangle(20,18,250,35,al_map_rgb(60,0,0));
                        float pv_ratio=(float)rpg_pv/rpg_pv_max;
                        al_draw_filled_rectangle(20,18,20+(int)(230*pv_ratio),35,pv_ratio>0.5f?G_GREEN:pv_ratio>0.25f?G_YELLOW:G_RED);
                        al_draw_textf(font_ui,COL_WHITE,135,19,ALLEGRO_ALIGN_CENTER,"PV %d/%d",rpg_pv,rpg_pv_max);
                        al_draw_textf(font_ui,G_YELLOW,20,42,0,"Argent: %d F",rpg_argent);
                        al_draw_textf(font_ui,COL_LIGHT_BLUE,20,63,0,"XP: %d",rpg_xp);
                        if(al_get_time()<rpg_notif_timer){al_draw_filled_rounded_rectangle(W/2-200,H-170,W/2+200,H-130,10,10,al_map_rgba(0,0,0,200));al_draw_text(font,G_YELLOW,W/2,H-158,ALLEGRO_ALIGN_CENTER,rpg_notif);}
                    }
                } else {
                    if(jeu_survole!=-1&&bg_games[jeu_survole]){draw_background_preserve_aspect(bg_games[jeu_survole],W,H);al_draw_filled_rectangle(0,0,W,H,al_map_rgba(0,0,0,100));}
                    else{al_draw_filled_rectangle(0,0,W,H,al_map_rgb(10,15,40));if(bg_jeux_main)draw_background_preserve_aspect(bg_jeux_main,W,H);}
                    int i;
                    for(i=0;i<6;i++){ALLEGRO_COLOR c_b=(jeu_survole==i)?al_map_rgba(255,255,255,255):al_map_rgba(255,255,255,180);al_draw_filled_rounded_rectangle(20,120+i*90,240,120+i*90+70,15,15,c_b);al_draw_text(font,COL_TEXT_DARK,40,142+i*90,0,noms_jeux[i]);}
                }
                draw_top_icons(); draw_bottom_nav();
                break;

            case PAGE_ENTRETIEN:
                draw_page_entretien(W,H);
                break;

            case PAGE_PROFIL:{
                al_draw_filled_rectangle(0,0,W,H,al_map_rgb(15,23,50));
                al_draw_filled_rectangle(0,H-150,W,H,al_map_rgb(10,15,35));
                draw_top_icons();

                /* Panneau principal */
                al_draw_filled_rounded_rectangle(W/2-340,75,W/2+340,H-108,20,20,
                    al_map_rgba(255,255,255,215));
                al_draw_text(font_big,COL_MAIN_BLUE,W/2,100,ALLEGRO_ALIGN_CENTER,"MON PROFIL");

                /* ---- Avatar avec bouton changer ---- */
                int av_cx=W/2-180, av_cy=200;
                /* Cercle de fond pulsant */
                {float p3=(float)(sin(al_get_time()*3)*0.5+0.5);
                al_draw_filled_circle(av_cx,av_cy,52+p3*4,al_map_rgba(29,78,216,(int)(80+p3*60)));}
                draw_profile_bubble(av_cx,av_cy,img_user_moi,true);

                /* Bouton "Changer" sous l'avatar */
                bool btn_chg_hov=false;
                {ALLEGRO_MOUSE_STATE ms_p; al_get_mouse_state(&ms_p);
                 btn_chg_hov=(ms_p.x>av_cx-50&&ms_p.x<av_cx+50&&ms_p.y>av_cy+32&&ms_p.y<av_cy+58);}
                al_draw_filled_rounded_rectangle(av_cx-50,av_cy+32,av_cx+50,av_cy+58,
                    8,8,btn_chg_hov?COL_MAIN_BLUE:al_map_rgba(29,78,216,180));
                al_draw_text(font_ui,COL_WHITE,av_cx,av_cy+40,ALLEGRO_ALIGN_CENTER,
                    show_avatar_picker?"Fermer":"Changer photo");

                /* Infos utilisateur à droite de l'avatar */
                int info_x=W/2-100;
                al_draw_textf(font_big,COL_TEXT_DARK,info_x,160,0,"%s",email_text);
                al_draw_text(font_ui,COL_TEXT_LIGHT,info_x,200,0,"Utilisateur ParkSmart");
                /* Badge avatar actuel */
                al_draw_textf(font_ui,COL_MAIN_BLUE,info_x,222,0,
                    "Avatar %d / %d",avatar_index+1,nb_avatars);

                /* ---- SELECTEUR D'AVATAR (grille) ---- */
                if(show_avatar_picker){
                    int grid_x=W/2-320, grid_y=270;
                    int cell=80, cols=8, pad=6;
                    int grid_w=cols*(cell+pad);
                    /* Fond du sélecteur */
                    al_draw_filled_rounded_rectangle(grid_x-10,grid_y-10,
                        grid_x+grid_w+10,grid_y+(int)(ceil((float)nb_avatars/cols))*(cell+pad)+20,
                        12,12,al_map_rgba(220,230,255,240));
                    al_draw_rounded_rectangle(grid_x-10,grid_y-10,
                        grid_x+grid_w+10,grid_y+(int)(ceil((float)nb_avatars/cols))*(cell+pad)+20,
                        12,12,COL_MAIN_BLUE,2);
                    al_draw_text(font_ui,COL_MAIN_BLUE,grid_x,grid_y-8,0,
                        "Choisissez votre photo de profil :");

                    ALLEGRO_MOUSE_STATE ms_av; al_get_mouse_state(&ms_av);
                    int ai3;
                    for(ai3=0;ai3<nb_avatars;ai3++){
                        int col=ai3%cols, row=ai3/cols;
                        int cx=grid_x+col*(cell+pad)+cell/2;
                        int cy=grid_y+12+row*(cell+pad)+cell/2;
                        bool hov=(ms_av.x>cx-cell/2&&ms_av.x<cx+cell/2&&
                                  ms_av.y>cy-cell/2&&ms_av.y<cy+cell/2);
                        bool sel=(ai3==avatar_index);
                        /* Fond cellule */
                        if(sel){
                            float p4=(float)(sin(al_get_time()*5)*0.5+0.5);
                            al_draw_filled_rounded_rectangle(cx-cell/2-4,cy-cell/2-4,
                                cx+cell/2+4,cy+cell/2+4,10,10,
                                al_map_rgba(0,200,80,(int)(150+p4*100)));
                            al_draw_rounded_rectangle(cx-cell/2-4,cy-cell/2-4,
                                cx+cell/2+4,cy+cell/2+4,10,10,G_GREEN,3);
                        } else if(hov){
                            al_draw_filled_rounded_rectangle(cx-cell/2-2,cy-cell/2-2,
                                cx+cell/2+2,cy+cell/2+2,8,8,al_map_rgba(66,133,244,160));
                        } else {
                            al_draw_filled_rounded_rectangle(cx-cell/2,cy-cell/2,
                                cx+cell/2,cy+cell/2,6,6,al_map_rgba(200,210,230,200));
                        }
                        /* Image avatar */
                        if(avatars[ai3]){
                            al_draw_scaled_bitmap(avatars[ai3],0,0,
                                al_get_bitmap_width(avatars[ai3]),
                                al_get_bitmap_height(avatars[ai3]),
                                cx-cell/2+2,cy-cell/2+2,cell-4,cell-4,0);
                        }
                        /* Numéro */
                        al_draw_textf(font_ui,sel?G_GREEN:COL_WHITE,cx,cy+cell/2-14,
                            ALLEGRO_ALIGN_CENTER,"%d",ai3+1);
                        /* Coche si sélectionné */
                        if(sel){
                            al_draw_filled_circle(cx+cell/2-8,cy-cell/2+8,10,G_GREEN);
                            al_draw_text(font_ui,COL_WHITE,cx+cell/2-8,cy-cell/2+2,
                                ALLEGRO_ALIGN_CENTER,"v");
                        }
                    }
                } else {
                    /* ---- Infos normales (sans picker) ---- */
                    al_draw_line(W/2-300,278,W/2+300,278,COL_TEXT_LIGHT,1);

                    /* Réservation active */
                    int places_reservees=0,place_active=-1,pi;
                    for(pi=0;pi<PLACES;pi++)
                        if(etat_parking[pi].occupee&&strcmp(etat_parking[pi].proprio,email_text)==0)
                        { places_reservees++;place_active=pi; }
                    al_draw_text(font_ui,COL_TEXT_LIGHT,W/2-300,290,0,"RESERVATION ACTIVE");
                    if(place_active>=0){
                        al_draw_filled_rounded_rectangle(W/2-300,315,W/2+300,385,10,10,
                            al_map_rgba(52,168,83,180));
                        al_draw_textf(font,COL_WHITE,W/2,330,ALLEGRO_ALIGN_CENTER,
                            "Place %d — %s %s",place_active+1,
                            etat_parking[place_active].marque,
                            etat_parking[place_active].matricule);
                        al_draw_textf(font_ui,COL_WHITE,W/2,355,ALLEGRO_ALIGN_CENTER,
                            "Depuis %s  |  Liberation : %s",
                            etat_parking[place_active].heure_reser,
                            etat_parking[place_active].date_liber);
                    } else {
                        al_draw_filled_rounded_rectangle(W/2-300,315,W/2+300,385,10,10,
                            al_map_rgba(200,200,200,180));
                        al_draw_text(font,COL_TEXT_LIGHT,W/2,342,ALLEGRO_ALIGN_CENTER,
                            "Aucune place reservee actuellement");
                    }

                    /* Scores */
                    al_draw_line(W/2-300,400,W/2+300,400,COL_TEXT_LIGHT,1);
                    al_draw_text(font_ui,COL_TEXT_LIGHT,W/2-300,412,0,"MEILLEURS SCORES");
                    al_draw_filled_rounded_rectangle(W/2-300,438,W/2-10,498,10,10,
                        al_map_rgba(66,133,244,160));
                    al_draw_text(font_ui,COL_WHITE,W/2-155,450,ALLEGRO_ALIGN_CENTER,"Snake");
                    al_draw_textf(font_big,COL_WHITE,W/2-155,466,ALLEGRO_ALIGN_CENTER,
                        "%d",snake_highscore);
                    al_draw_filled_rounded_rectangle(W/2+10,438,W/2+300,498,10,10,
                        al_map_rgba(251,188,5,200));
                    al_draw_text(font_ui,COL_TEXT_DARK,W/2+155,450,ALLEGRO_ALIGN_CENTER,"Tetris");
                    al_draw_textf(font_big,COL_TEXT_DARK,W/2+155,466,ALLEGRO_ALIGN_CENTER,
                        "%d",tetris_highscore);
                }

                /* Bouton Déconnexion */
                al_draw_filled_rounded_rectangle(W/2-110,H-200,W/2+110,H-158,10,10,
                    al_map_rgba(234,67,53,220));
                al_draw_text(font,COL_WHITE,W/2,H-186,ALLEGRO_ALIGN_CENTER,"Deconnexion");
                draw_bottom_nav();
            } break;
            }
        }

        /* Notification flottante */
        if(al_get_time()<notif_timer){al_draw_filled_rounded_rectangle(W/2-300,20,W/2+300,80,15,15,al_map_rgba(0,0,0,220));al_draw_text(font,COL_WHITE,W/2,38,1,notif_text);}

        /* Sidebar */
        if(sidebar_ouverte){
            al_draw_filled_rectangle(0,0,400,H,al_map_rgba(0,0,0,60));
            al_draw_filled_rectangle(0,0,330,H,COL_WHITE);
            al_draw_filled_rectangle(0,0,330,140,COL_MAIN_BLUE);
            draw_profile_bubble(50,70,img_user_moi,false);
            al_draw_textf(font,COL_WHITE,90,50,0,"%s",email_text);
            al_draw_text(font_ui,al_map_rgb(180,200,255),90,80,0,"Utilisateur connecte");
            al_draw_line(295,15,320,40,G_RED,4);al_draw_line(320,15,295,40,G_RED,4);
            al_draw_text(font,COL_TEXT_DARK,30,165,0,"Parking");
            al_draw_line(20,195,310,195,COL_LIGHT_BLUE,1);
            al_draw_text(font,G_RED,30,205,0,"Deconnexion");
        }

        al_flip_display();
        al_rest(0.01);
    }

cleanup:
    closesocket(sock); WSACleanup();
    if(notif_sound) al_destroy_sample(notif_sound);
    if(bg_splash) al_destroy_bitmap(bg_splash);
    if(bg_p1) al_destroy_bitmap(bg_p1);
    if(bg_p2) al_destroy_bitmap(bg_p2);
    if(bg_p3) al_destroy_bitmap(bg_p3);
    if(bg_chat) al_destroy_bitmap(bg_chat);
    if(bg_profil) al_destroy_bitmap(bg_profil);
    if(bg_jeux_main) al_destroy_bitmap(bg_jeux_main);
    if(bg_snake_game) al_destroy_bitmap(bg_snake_game);
    if(bg_tetris_game) al_destroy_bitmap(bg_tetris_game);
    if(img_ia) al_destroy_bitmap(img_ia);
    /* Les avatars partagent parfois le même bitmap que img_user_moi, donc ne libérer
       que ceux qui ne sont pas img_user_moi ou img_user_autre */
    {int ai2;for(ai2=0;ai2<nb_avatars;ai2++) if(avatars[ai2]&&avatars[ai2]!=img_user_moi) al_destroy_bitmap(avatars[ai2]);}
    {int pi5;for(pi5=0;pi5<MAX_PAIRS;pi5++) if(pair_avatars[pi5]) al_destroy_bitmap(pair_avatars[pi5]);}
    /* Libérer buffers de réception avatars */
    {int ai3;for(ai3=0;ai3<nb_avtr_recv;ai3++){if(avtr_recv[ai3].b64_buf)free(avtr_recv[ai3].b64_buf);if(avtr_recv[ai3].flags)free(avtr_recv[ai3].flags);}}
    if(img_user_moi) al_destroy_bitmap(img_user_moi);
    if(img_user_autre) al_destroy_bitmap(img_user_autre);
    if(img_entretien) al_destroy_bitmap(img_entretien);
    if(img_select_screen) al_destroy_bitmap(img_select_screen);
    if(img_c1) al_destroy_bitmap(img_c1);
    if(img_c2) al_destroy_bitmap(img_c2);
    if(img_c3) al_destroy_bitmap(img_c3);
    if(img_c4) al_destroy_bitmap(img_c4);
    if(img_bank) al_destroy_bitmap(img_bank);
    if(img_momo) al_destroy_bitmap(img_momo);
    if(img_mtn) al_destroy_bitmap(img_mtn);
    {int k2;for(k2=0;k2<6;k2++) if(bg_games[k2]) al_destroy_bitmap(bg_games[k2]);}
    {int p2;for(p2=0;p2<NB_PERSOS;p2++) if(img_persos[p2]) al_destroy_bitmap(img_persos[p2]);}
    {int si3;for(si3=0;si3<nb_stickers;si3++) if(stickers[si3]) al_destroy_bitmap(stickers[si3]);}
    al_destroy_display(disp);
    return 0;
}
