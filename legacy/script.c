/************************           SCRIPT        ************************/
/* 
 DATA      VERSAO    DESCRICAO
--------   ------    -----------------------------------------------------
23/10/96    2.00     PRIMEIRO RELEASE
23/10/96    2.00     IMPLEMENTACAO DO BLOCO IF / ENDIF
23/10/96    2.00     IMPLEMENTACAO DO ELSE. 
26/11/96    1.0      WIZSCRIPT - PARSE ON LOAD
*/

#ifdef WIN32
#define SEMPOSTBUF
#endif

/***************************      INCLUSOES       ************************/
#define INCL_DOSPROCESS
#define INCL_DOS
#ifdef WIN32
#include <windows.h>
#include <mmsystem.h>
#include <winbase.h>
#else
#include <os2.h>
#endif
#include <stdio.h>
#include <direct.h>
#include <math.h>
#include <conio.h>
#include <time.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys\types.h>
#include <sys\stat.h>
#include <process.h>

#ifdef WIN32
#define INCL_WIZ
#endif
#include <wiz.h>

/****************************       MACROS      *****************************/


/************************      FUNCOES EXTERNAS     *************************/


/***********************      VARIAVEIS EXTERNAS     ************************/

/***************************      CONSTANTES      ***************************/

#define SCRIPT_MSG   (WIZ_USER_MSG + 13)
#define MANAGER_MSG  (WIZ_USER_MSG + 14)
#define GTI_USER_MSG (WIZ_USER_MSG + 15)
#define AFTER_MSG    (WIZ_USER_MSG + 16)
#define NO_AFTER_MSG (WIZ_USER_MSG + 17)

#define TRUE          1
#define FALSE         0
#define WVAR     double
#define NUMVARS    2048
#define NUMGATES   2048
#define NUM_LAB    1024
#define LAB_LEN      10
#define FOR_NEST     25
#define SUB_NEST     25

#define MAXHORAS (2 * 60 * 60 * 1000)

#define DELIMITER       1
#define VARIABLE        2
#define NUMBER          3
#define COMMAND         4
#define STRING          5
#define QUOTE           6

#define PRINT           1
#define INPUT           2
#define IF              3
#define THEN            4
#define FOR             5
#define NEXT            6
#define TO              7 
#define GOTO            8
#define EOL             9
#define FINISHED       10
#define GOSUB          11
#define RETURN         12
#define END            13
#define STEP           14
#define MACRO          15
#define BEEP           16
#define NOBEEP         17
#define NEWADDRESS     18
#define COPYSTR        19
#define STRLEN         20
#define COMPSTR        21
#define AFTER          22
#define TRACEALL       23
#define NOTRACE        24
#define REM            25
#define WHEN           26
#define ABS            27
#define SIN            28
#define COS            29
#define FLOOR          30
#define SQRT           31
#define LOG            32
#define LN             33
#define DAY            34
#define MONTH          35
#define YEAR           36
#define HOUR           37
#define MINUTE         38
#define SECOND         39
#define OPEN           46
#define CLOSE          47
#define WRITE          48
#define READ           49
#define AS             50
#define SHELL          51
#define VPTITLE        52
#define VPSHOW         53
#define VPHIDE         54
#define VPMIN          55
#define VPMAX          56
#define VPRESTORE      57
#define RLOAD          58
#define RSAVE          59
#define ZONE           60
#define WAIT           61
#define GETUSER        62
#define VPSWITCH       63
#define VPOPEN         64
#define VPCLOSE        65
#define GETSERNUM      66
#define TOLOWER        67
#define TOUPPER        68
#define MID            70
#define SHOWLAYER      75
#define HIDELAYER      76
#define STARTALERT     78
#define STRCAT         80
#define EXIT           81
#define RESTORELAYER   82
#define INDIRECT       83
#define NONE           84
#define FLUSH          85
#define RENAME         86
#define DELETA         87
#define MKDIR          88
#define RMDIR          89
#define CHDIR          90
#define STR            91
#define VAL            92
#define LOGIN          93
#define VERIFYUSER     94
#define GETBKPMODE     95
#define SETBKPMODE     96
#define VPSIZE         97
#define VPMOVE         98
#define VPSIZEMOVE     99
#define VPQUERY       100
#define LAYERSTATUS   101
#define SETBIT        102
#define RESETBIT      103
#define TOGGLEBIT     104
#define AND           105
#define OR            107
#define XOR           109
#define NOT           110
#define MIN           111
#define MAX           112
#define NOAFTER       113
#define READGATE      114
#define READBLOCK     115
#define RELOADMACROS  116
#define SIMULATE      117
#define SENDMSG       118
#define RECMSG        119
#define POSTMSG       120
#define ON            121
#define NEWALERT      122
#define ACKALERT      123
#define ENDALERT      124
#define STAMPALERT    125
#define SETALERTTEXT  126
#define CLOCK         127
#define EXIST         128
#define ENDIF         129
#define XELSE         130
#define UNACKEDALERT  131
#define PUSH          132
#define POP           133
#define EXITFOR       134
#define GETNETCFG     135
#define GETSTATION    136
#define MBOX          137
#define PLAY			 138
#define CONSOLETITLE	 139
#define DECIMALPOINT  140


#define CR           0x0d
#define LF           0x0a
#define IGUAL           1
#define DIFERENTE       2
#define MAIOR           3
#define MENOR           4
#define MAIORIGUAL      5
#define MENORIGUAL      6

/***************************      ESTRUTURAS      ***************************/

#define MAXSTACK 128
int    wbstack = 0;
struct _pushpop
{
   WVAR   valor;
} PushPop[MAXSTACK];

struct _msg_desc
{
   WIZ_MSG_TYPE   tipo;
   char            *nome;
} MsgDesc[] =
{
   WIZ_SIGNAL_SHUT        ,"SIGNAL_SHUT",
   WIZ_GATE_VAL           ,"GATE_VAL",
   WIZ_GATE_STR           ,"GATE_STR",
   WIZ_GATE_FLAG          ,"GATE_FLAG",
   WIZ_GENERAL            ,"GENERAL",
   WIZ_ALERT_MSG          ,"ALERT_MSG",
   WIZ_ALERT_LAST_MSG     ,"ALERT_LAST_MSG",
   WIZ_ALERT_END_OPEN     ,"ALERT_END_OPEN",
   WIZ_LOST_MSG           ,"LOST_MSG",
   WIZ_NEW_GROUP          ,"NEW_GROUP",
   WIZ_ALERT_NEW_OPEN     ,"ALERT_NEW_OPEN",
   WIZ_ALERT_UNACK        ,"ALERT_UNACK",
   WIZ_NET_MSG            ,"NET_MSG",
   WIZ_GATE_DEF_MSG       ,"GATE_DEF_MSG",
   WIZ_ALERT_DEF_MSG      ,"ALERT_DEF_MSG",
   0                      ,"",
};

#define SIMB1     "+-=()%~*/<>&|,^; "
#define SIMB2     "=&|><"

struct _delim
{
   char  *str;
} delim [] =
{
   "+",   "-",    "=",    "*",    "/",
   "(",   ")",    "%",    "~",    "<",
   ">",   "&",    "|",    ">=",   "<=",
   "<>",  ">>",   "<<",   "^",    ",",
   "",
};

struct _tabrel
{
   char     *txt;
   int      val;
} tabrel[] =
{
   "=",  IGUAL,
   "<>", DIFERENTE,
   ">",  MAIOR,
   "<",  MENOR,
   ">=", MAIORIGUAL,
   "<=", MENORIGUAL,
   "",   0,
};

struct label
{
   char     name[LAB_LEN];
   char     *p;            // aponta para o destino do label no arquivo fonte
};

// 3 labels especiais para o comando ON alert
char  *pAlertNew, *pAlertAck, *pAlertEnd, *pUnAckedAlert;
int   alertsupportactive = FALSE;

struct commands
{
   char     *command;
   int      tok;
   int      lencmd;
} table [] =
{
   "when",           WHEN,    0,
   "then",           THEN,    0,
   "goto",           GOTO,    0,
   "if",             IF,      0,
   "end",            END,     0,
   "rem",            REM,     0,
   "endif",            ENDIF,    0,
   "else",            XELSE,     0,
   "for",            FOR,     0,
   "next",           NEXT,    0,
   "to",             TO,      0,
   "step",           STEP,    0,
   "exitfor",         EXITFOR,      0,
   "gosub",          GOSUB,      0,
   "return",         RETURN,     0,
   "print",          PRINT,      0,
   "input",          INPUT,      0,
   "macro",          MACRO,      0,
   "address",        NEWADDRESS,    0,
   "beep",           BEEP,    0,
   "nobeep",         NOBEEP,     0,
   "strcpy",         COPYSTR,    0,
   "strcmp",         COMPSTR,    0,
   "strlen",         STRLEN,     0,
   "after",          AFTER,      0,
   "noafter",        NOAFTER,    0,
   "traceall",       TRACEALL,      0,
   "notrace",        NOTRACE,    0,
   "abs",            ABS,     0,
   "sin",            SIN,     0,
   "cos",            COS,     0,
   "floor",          FLOOR,      0,
   "sqrt",           SQRT,    0,
   "log",            LOG,     0,
   "ln",             LN,      0,
   "day",            DAY,     0,
   "month",          MONTH,      0,
   "year",           YEAR,    0,
   "hour",           HOUR,    0,
   "minute",         MINUTE,     0,
   "second",         SECOND,     0,
   "as",             AS,      0,
   "open",           OPEN,    0,
   "close",          CLOSE,      0,
   "write",          WRITE,      0,
   "flush",          FLUSH,      0,
   "rename",         RENAME,     0,
   "delete",         DELETA,     0,
   "read",           READ,    0,
   "shell",          SHELL,      0,
   "vpsize",         VPSIZE,     0,
   "vpmove",         VPMOVE,     0,
   "vpsizemove",     VPSIZEMOVE,    0,
   "vpquery",        VPQUERY,    0,
   "vptitle",        VPTITLE,    0,
   "vpshow",         VPSHOW,     0,
   "vphide",         VPHIDE,     0,
   "vpmin",          VPMIN,      0,
   "vpmax",          VPMAX,      0,
   "vprestore",      VPRESTORE,     0,
   "vpswitch",       VPSWITCH,      0,
   "vpopen",         VPOPEN,     0,
   "vpclose",        VPCLOSE,    0,
   "rload",          RLOAD,      0,
   "rsave",          RSAVE,      0,
   "zone",           ZONE,    0,
   "wait",           WAIT,    0,
   "getuser",        GETUSER,    0,
   "getsernum",      GETSERNUM,     0,
   "ucase",          TOUPPER,    0,
   "lcase",          TOLOWER,    0,
   "mid",            MID,     0,
   "strcat",         STRCAT,     0,
   "startalert",     STARTALERT,    0,
   "exit",           EXIT,    0,
   "layershow",      SHOWLAYER,     0,
   "layerhide",      HIDELAYER,     0,
   "layerstatus",    LAYERSTATUS,      0,
   "layerrestore",   RESTORELAYER,     0,
   "indirect",       INDIRECT,      0,
   "mkdir",          MKDIR,      0,
   "rmdir",          RMDIR,      0,
   "chdir",          CHDIR,      0,
   "str",            STR,     0,
   "val",            VAL,     0,
   "login",          LOGIN,      0,
   "verifyuser",     VERIFYUSER,    0,
   "getbkpmode",     GETBKPMODE,    0,
   "setbkpmode",     SETBKPMODE,    0,
	"getnetcfg",      GETNETCFG,     0,
	"getstation",     GETSTATION,    0,
   "setbit",         SETBIT,     0,
   "resetbit",       RESETBIT,      0,
   "togglebit",      TOGGLEBIT,     0,
   "not",            NOT,     0,
   "and",            AND,     0,
   "or",             OR,      0,
   "xor",            XOR,     0,
   "min",            MIN,     0,
   "max",            MAX,     0,
   "readgate",       READGATE,      0,
   "readblock",      READBLOCK,     0,
   "reloadmacros",   RELOADMACROS,     0,
   "simulate",       SIMULATE,      0,
   "sendmsg",        SENDMSG,    0,
   "recmsg",         RECMSG,     0,
   "on",             ON,      0,
   "newalert",       NEWALERT,      0,
   "ackalert",       ACKALERT,      0,
   "endalert",       ENDALERT,      0,
   "unackedalert",   UNACKEDALERT,     0,
   "stampalert",     STAMPALERT,    0,
   "setalerttext",   SETALERTTEXT,     0,
   "exist",          EXIST,      0,
   "clock",          CLOCK,      0,
   "push",           PUSH,    0,
   "pop",            POP,     0,
	"msgbox",			MBOX,    0,
	"play",				PLAY,    0,
	"consoletitle",   CONSOLETITLE,     0,
	"decimalpoint",   DECIMALPOINT, 0,
   "",               END,        0,          // marca o fim da tabela
};

struct _funcoes
{
   char  *func;
   int   cod;
} funcoes[] =
{
   "abs",   ABS,  
   "sin",   SIN,
   "cos",   COS,
   "floor", FLOOR,
   "sqrt",  SQRT,
   "log",   LOG,
   "ln",    LN,
   "day",   DAY,
   "month", MONTH,
   "year",  YEAR,
   "hour",  HOUR,
   "minute",MINUTE,
   "second",SECOND,
   "clock", CLOCK,
   "",      0,
};

struct label label_table[NUM_LAB];

struct for_stack
{
   int         var;
   WVAR        target;
   WVAR        step;
   char        *loc;
} fstack [FOR_NEST];

struct for_stack fpop[];   // pilha para FOR NEXT

/************************      VARIAVEIS GLOBAIS     ************************/
#define   STOP      0
#define   PAUSE      1
#define   RUN      2

#define  DEBUG_MESSAGES 1
#define  DEBUG_GATES    2

int      debug;

char     pontodecimal = '.';
int      running = STOP;
int      temafter = 0;
int      temindirect = 0;
double   inrun = 0;
USHORT   Agent;
USHORT   SerialNum;
double   TempoNoAr = 0;
char     *comandoend = "END";
int      no_block_if = FALSE;

WIZ_HOOK    hook;
WIZ_HOOK    hook2;

int   traceall = FALSE;

int ifligado = FALSE;

int parsing = FALSE;

int inicializando = 0;

WIZ_GT_ID gatelist[NUMGATES];

int totalgates = 0;
int totalvars = 0;
int totalstrings = 0;

int alertnewsupport = 0;
int alertacksupport = 0;
int alertendsupport = 0;
int unackedsupport = 0;


// variaveis de sistema
// _class = classe valida em ON
// _userclass = classe em STARTALERT
int    _familia,  _severidade, _zona,    _atrib,  _target, _class;
int    _alertid,  _alerttext, _alertzone,_alertsev, _alertfamily, _userclass;
int    _alertdate, _alerttime;
int    _maxzone,    _minzone, _maxsev, _minsev;
int    _unackedalert;

int    _vartime,  _vardate;
int    _vardia,   _varmes,     _varano;
int    _varhora,  _varmin,     _varseg;
int    _vardias,  _varmess,    _varanos;
int    _varhoras, _varmins,    _varsegs;

// armazena a expressao a ser analisada
char *prog;
char *xprog;
char *cl;      // current line

char   str1[256], str2[256];

// estrutura para o comando after
struct _after
{
   WIZ_GT_ID   id;      // indice da variavel
   WIZ_GT_VAL  valor;
   double      tempo;
};

#define NUMINDIRECT 256
struct   _indirect
{
   WIZ_GT_ID   g1;
   WIZ_GT_ID   g2;
} tabind[NUMINDIRECT];

#define GATE  1      // a variavel e' um gate
#define DUMMY 2      // e' uma variavel interna ao basic
#define ATIVACOES 128
struct _gate
{
   char           nome[48];
   int            wiztipo;
   int            tipo;
   WIZ_GT_ID      id;
   WVAR           valor;
   WVAR           max;
   WVAR           min;
   char           *prog[ATIVACOES];    // um gate pode ir ativar ate x linhas
} gate[NUMVARS];

#define MAXSTRINGS 256

// estrutura para variaveis string
struct _string
{
   char           nome[33];
   char           valor[81];
} str[MAXSTRINGS];

char token [512];
int  token_type, tok;

char *gstack[SUB_NEST];    // pilha para GOSUB

int   ftos, gtos;          // ponteiro das pilhas

// alocacao dinamica para o programa
char  *p_buf;

   LONG           frequencia = 0L,
                  timeon     = 1000L,
                  timeoff    = 1000L;

// file mode
#define FNONE  0
#define FREAD  1
#define FWRITE 2
#define FRW    3

struct _arquivos
{
   char     nome[128];      // formato 8.3
   FILE     *fd;
   int      modo;
} fcb[16];

int protegido = TRUE;

char senhadigitada[128] = "0";
char nome_do_cliente  [16];
/*****************      INCLUSOES DE VARIAVEIS GLOBAIS      *****************/


/******************      VARIAVEIS LOCAIS (ESTATICAS)      ******************/


/*****************      DEFINICAO PREVIA DE FUNCOES      ********************/
int load_program (char *fname);
void ParseProgram (void);
void IncluiGates (int gate);
void assignment (void);
void print(void);
void scan_labels (void);
void find_eol (void);
int get_next_label (char *s);
char *find_label (char *s);
void exec_goto (void);
int get_ind (char *nome);
int getindstr (char *nome);
void label_init (void);
void exec_if (void);
void exec_else (void);
void exec_when (void);
void exec_push(void);
void exec_pop(void);
void exec_for (void);
void exec_next (void);
void exec_exitfor (void);
void fpush (struct for_stack);
struct for_stack forpop (void);
void input (void);
void gosub (void);
void greturn (void);
void gpush (char *s);
char *gpop (void);
void get_exp (WVAR *result);
static void expOR(WVAR *result);
static void expAND(WVAR *result);
static void expNOT(WVAR *result);
static void expREL(WVAR *result);
static void expBXOR (WVAR *result);
static void expBOR (WVAR *result);
static void expBAND (WVAR *result);
static void expSHIFTL (WVAR *result);
static void expSHIFTR (WVAR *result);
static void expMIN (WVAR *result);
static void expMAX (WVAR *result);
static void level2(WVAR *result);
static void level3 (WVAR *result);
static void level4 (WVAR *result);
static void level5 (WVAR *result);
static void level55 (WVAR *result);
static void level6 (WVAR *result);
static void primitive (WVAR *result);
static void arith (char o, WVAR *r, WVAR *h);
static void unary (char o, WVAR *r);
int get_token (void);
void putback(void);
int look_up (char *s);
int isdelim (char c);
int iswhite (char c);
int cria_var (char *nome);
int cria_var_str (char *nome);
void caifora (int codigo);
void AguardaEvento (void);
void ExecutaLinha (void);
void BeepTask (void * args);
void exec_macro (void);
void exec_newaddress (void);
void exec_beep (void);
void exec_nobeep (void);
void copystr (void);
void compstr (void);
void exec_strlen (void);
void exec_tolower (void);
void exec_toupper (void);
void exec_mid (void);
void exec_strcat (void);
void ExecutaFuncoes (int funcao, WVAR *result);
void exec_open (void);
void exec_close (void);
void exec_flush (void);
void exec_rename (void);
void exec_delete (void);
void exec_mkdir (void);
void exec_rmdir (void);
void exec_chdir (void);
void exec_write (void);
void exec_shell (void);
void exec_read (void);

void exec_vptitle (void);
void exec_vpshow (void);
void exec_vphide (void);
void exec_vpmin (void);
void exec_vpmax (void);
void exec_vprestore (void);
void exec_vpswitch (void);
void exec_vpopen (void);
void exec_vpclose (void);

void exec_vpsize (void);
void exec_vpmove (void);
void exec_vpsizemove (void);
void exec_vpquery (void);

void exec_rload (void);
void exec_rsave (void);

void exec_zone (void);
void exec_wait (void);
int ret_string (char *str);
void exec_getusername (void);
void exec_getsernum (void);
int GeraPWD (void);
void exec_startalert (void);
void exec_stampalert (void);
void exec_setalerttext (void);
void exec_exist (void);
void exec_showlayer (void);
void exec_hidelayer (void);
void exec_layerstatus (void);
void exec_restorelayer (void);
void exec_indirect (void);
void exec_str (void);
void exec_val (void);
void exec_login (void);
void exec_verifyuser (void);
void exec_getbkpmode (void);
void exec_setbkpmode (void);
void exec_GetNetCfg (void);
void exec_GetStation (void);

void exec_setbit (void);
void exec_resetbit (void);
void exec_togglebit (void);

void exec_noafter (void);
void exec_readgate (void);
void exec_readblock (void);
void exec_reloadmacros (void);
void exec_simulate (void);
void exec_sendmsg (void);
void exec_recmsg (char *msg);
void montastr (char *saida);
void updatesysvar (void);

void TrataOn(void);
void exec_msgbox (void);
void exec_play (void);
void execconsoletitle (void);
void decimalpoint (void);
void UpdateAlertTime (time_t inicio, USHORT milisec);
void TrataAlert(WIZ_MSG *msg);
void usage (void);
void *RetMsgName (WIZ_MSG_TYPE tipo);

/*DF-------------------------------------------------------------------------
 * MAIN - Wizcon Basic Interpreter
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
int main (int argc, char *argv[])
{

   USHORT   rc;
   int     beeptaskid;
   int      i, j, l, m = 999;
   //HINSTANCE dll;

   //dll = LoadLibrary ("vdba");

   for (i = 0; *table[i].command; i++)
      table[i].lencmd = strlen(table[i].command);

   inicializando = 1;

	printf ("WizScript version 1.0\n");
	printf ( "Copyright (C) NOVA Sistemas 1996,1997 All rights reserved.\n");

   if (argc < 2)
   {
      usage();
      caifora (99);
   }

   for (i = 2; i <= argc - 1; i++)
   {
      if (argv[i][0] == '-')
      {
         switch (toupper(argv[i][1]))
         {
            // password
            case 'P':
               strcpy (senhadigitada, &argv[i][2]);
               break;

            // IF ELSE ENDIF desabilitado
            case 'B':
               no_block_if = TRUE;
               break;

            case 'T':
               traceall = 1;
               break;

            case 'D':
               switch (toupper(argv[i][2]))
               {
                  case '1':
                     debug |= DEBUG_MESSAGES;
                     break;
                  case '2':
                     debug |= DEBUG_GATES;
                     break;

                  default: 
                     printf ("invalid flag (%s)\n",argv[i]);
                     usage();
                     caifora (99);
                     break;
               }
               break;

            default:
               printf ("invalid flag (%s)\n",argv[i]);
               usage();
               caifora (99);
               break;
         }
      }
      else
      {
         printf ("invalid flag (%s)\n",argv[i]);
         usage();
         caifora (99);
      }
   }

   // carrega o programa
   if (!load_program (argv[1]))
      caifora (99);

   protegido = GeraPWD();

   // separa o nome do programa sem path, extensao para o nome do cliente
   j = strlen(argv[1]);

   // procura a ultima barra (\) ou o inicio da palavra
   for (l = j - 1; l > 0; l--)
   {
      if (argv[1][l] == '\\')
      {
         // parado no primeiro caracter do nome
         l++;
         break;
      }
      // achou o ponto da extensao, marca o fim
      if (argv[1][l] == '.')
      {
         if (m == 999)
            m = l;
      }
   }

   // l aponta para o inicio e m para o fim (se achou extensao!!)
   if (m == 999)
      m = j - 1;  // agora eh o fim!!

   for (i = 0; i < sizeof(nome_do_cliente); i++)
   {
      nome_do_cliente[i] = argv[1][l++];
      if (l >= m)
         break;
   }
   if (i < sizeof(nome_do_cliente))
      nome_do_cliente[i+1] = 0;

   strupr (nome_do_cliente);

   printf ("Client name (%s) - ", nome_do_cliente);

   if (protegido)
      printf ("DEMO");
	else
		printf ("FULL");

   printf (" VERSION\n");

   for (i = 0; i < 16; i++)
   {
      fcb[i].nome[0] = 0;
      fcb[i].fd = NULL;
      fcb[i].modo = FNONE;
   }

   for (i = 0; i < NUMINDIRECT; i++)
   {
      tabind[i].g1 = 99999;
      tabind[i].g2 = 99999;
   }

#ifdef WIN32
   beeptaskid  = _beginthread (BeepTask, 8192, NULL);
#else
   beeptaskid  = _beginthread (BeepTask,  NULL, 8192, NULL);
#endif

   if (beeptaskid == -1)
   {
      printf ("Fatal error while creating beep task\n\a");
      exit (2);
   }

   rc = Wiz5MkClient (nome_do_cliente, WIZ_CLIENT, 0L, &hook);

   if (rc != WIZ_NO_ERR)
   {
      printf ("WIZPRO NOT RUNNING !!!!!\n");
      exit(1);
   }

   prog = p_buf;

   // procura os labels do programa
   scan_labels();

   parsing = TRUE;
   ParseProgram();
   parsing = FALSE;

   // cria as variaveis para alerts
   // as variaveis serao utilizadas como parametros default
   // e deverao ser consideras com variaveis internas do GTi

   i = get_ind ("TARGET");          // 0 0 1 = 1 - Printer
                                    // 0 1 0 = 2 - Annunciator (*DEFAULT)
                                    // 0 1 1 = 3 - Printer + Annunciator
                                    // 1 0 0 = 4 - Popup
                                    // 1 0 1 = 5 - Printer + Popup
                                    // 1 1 0 = 6 - Annunciator + Popup
                                    // 1 1 1 = 7 - Printer + Ann + Popup
   gate[i].valor = 2;

   i = get_ind ("SEVERITY");        // default = 20
   gate[i].valor = 20;

   i = get_ind ("ALERTZONE");       // default = 0

   i = get_ind ("ALERTATT");        // default = HISTORY
   gate[i].valor = 16;              // discard = 1
                                    // auto ack = 2
                                    // auto end = 4
                                    // history  = 16
                                    // system wide = 32
                                    // ack class = 64

   // variaveis para alert support
   _alertid      = get_ind ("ALERTID");
   _alerttext    = get_ind ("$ALERTTEXT");
   _alertzone    = get_ind ("ALERTZONE");
   _alertsev     = get_ind ("ALERTSEV");
   _alertfamily  = get_ind ("$ALERTFAMILY");
   _alertdate    = get_ind ("$ALERTDATE");
   _alerttime    = get_ind ("$ALERTTIME");
   _userclass    = get_ind ("USERCLASS");
   _class        = get_ind ("ALERTCLASS");
   _maxsev       = get_ind ("MAXSEV");
   _minsev       = get_ind ("MINSEV");
   _maxzone      = get_ind ("MAXZONE");
   _minzone      = get_ind ("MINZONE");
   _unackedalert = get_ind ("UNACKEDALERTS");

   // atualiza variaveis de string de tempo
   _vartime  = get_ind ("$TIME");
   _vardate  = get_ind ("$DATE");
   _vardias  = get_ind ("$DAY");
   _varmess  = get_ind ("$MONTH");
   _varanos  = get_ind ("$YEAR");
   _varhoras = get_ind ("$HOUR");
   _varmins  = get_ind ("$MINUTE");
   _varsegs  = get_ind ("$SECOND");


   //////////////////////////////////////////////////////////////////////
   // ordenar os gates aqui, para pesquisa binaria
   //////////////////////////////////////////////////////////////////////

   {
      int      inter, ix, jx;
      struct   _gate tmp;

      for (inter = totalvars / 2; inter > 0; inter /= 2)
      {
         for (ix = inter; ix < totalvars; ix++)
         {
            for (jx = ix - inter; jx >= 0; jx -= inter)
            {
               if (strcmp (gate[jx].nome, gate[jx + inter].nome) <= 0)
                  break;
               memcpy (&tmp, &gate[jx], sizeof (struct _gate));
               memcpy (&gate[jx], &gate[jx + inter], sizeof (struct _gate));
               memcpy (&gate[jx + inter], &tmp, sizeof (struct _gate));
            }
         }
      }
   }

   // variaveis globais para o C e de sistema para o BASIC
   _familia = get_ind ("$FAMILY");
   strcpy (str[_familia].valor, "SCRIPT");
   _severidade = get_ind ("SEVERITY");
   _zona     = get_ind ("ALERTZONE");
   _atrib    = get_ind   ("ALERTATT");
   _target   = get_ind  ("TARGET");
   _vartime  = get_ind ("$TIME");
   _vardate  = get_ind ("$DATE");

   _vardias  = get_ind ("$DAY");
   _varmess  = get_ind ("$MONTH");
   _varanos  = get_ind ("$YEAR");
   _varhoras = get_ind ("$HOUR");
   _varmins  = get_ind ("$MINUTE");
   _varsegs  = get_ind ("$SECOND");

   // variaveis para alert support
   _alertid      = get_ind ("ALERTID");
   _alerttext    = get_ind ("$ALERTTEXT");
   _alertzone    = get_ind ("ALERTZONE");
   _alertsev     = get_ind ("ALERTSEV");
   _alertfamily  = get_ind ("$ALERTFAMILY");
   _alertdate    = get_ind ("$ALERTDATE");
   _alerttime    = get_ind ("$ALERTTIME");
   _userclass    = get_ind ("USERCLASS");
   _class        = get_ind ("ALERTCLASS");
   _maxsev       = get_ind ("MAXSEV");
   gate[_maxsev].valor = 50000;
   _minsev       = get_ind ("MINSEV");
   _maxzone      = get_ind ("MAXZONE");
   gate[_maxzone].valor = 50000;
   _minzone      = get_ind ("MINZONE");
   _unackedalert = get_ind ("UNACKEDALERTS");

   prog = p_buf;

   ftos = gtos = 0;

   rc = Wiz5RqGateMsg (hook, totalgates, gatelist, WIZ_ADD_CLIENT);
   if (rc != WIZ_NO_ERR)
   {
      printf ("FATAL ERROR. In RqGateMsg error is (%d)\n\n", rc);
      exit(1);
   }

   // pega o hook da tarefa after
   rc = Wiz5GetHook (hook, "__timed", &hook2);
   if (rc != WIZ_NO_ERR)
   {
      if (temafter)
         printf ("Warning. Timed functions disabled. AFTER task is down !!\a\n");
      hook2 = 0;
   }

   // executa startup code
   prog = xprog;

   running = RUN;

   ExecutaLinha();

   inrun = clock();

   inicializando = 0;

   // se encontrou comando ON ALERT
   if (alertnewsupport |
       alertacksupport |
       alertendsupport)
   {
      rc = Wiz5RqAlertMsg (hook, WIZ_ADD_CLIENT, NULL,
           (USHORT) gate[_minsev].valor, (USHORT) gate[_maxsev].valor,
            ALERT_USER_CLASS | ALERT_POP_UP_BUZZ | LOGIN_CLASS |
            COMERR_CLASS | DISKFULL_CLASS | ALERT_POP_UP |
            ALERT_ANNUNCIATOR| ALERT_PRINTER,
      (USHORT) gate[_minzone].valor, (USHORT) gate[_maxzone].valor,
           0, NULL);
      if (rc != WIZ_NO_ERR)
      {
        printf ("FATAL ERROR. In RqAlertMsg error is (%d)\n\n", rc);
        exit(1);
      }

   }

   // se encontrou ON UNACKEDALERT
   if (unackedsupport)
   {
      rc = Wiz5RqUnAckedAlerts (hook, WIZ_ADD_CLIENT);
      if (rc != WIZ_NO_ERR)
      {
        printf ("FATAL ERROR. In RqUnAckedAlerts error is (%d)\n\n", rc);
        exit(1);
      }
   }

   for (;;)
   {
      AguardaEvento();
   }

   return 0;
}

/*DF-------------------------------------------------------------------------
 * LOAD_PROGRAM - Carrega o programa fonte
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
int load_program (char *fname)
{
   FILE     *fp;
   char     c;
   ULONG    i = 0, j;

   if (!(fp = fopen (fname, "rb")))
   {
      printf ("Input file not found\n");
      return 0;
   }

   // aloca memoria para o programa
   i = fseek (fp, 0, SEEK_END);
   if (i)
      return 0;

   i = ftell (fp);
   if ((long)i == -1)
      return 0;

   p_buf = (char *)calloc (i, sizeof(char));

   if (!p_buf)
   {
      printf ("memory allocation error\n");
      caifora (99);
   }
   xprog = prog = p_buf;

   // printf ("Program size is %d bytes\n", i);

   fseek (fp, 0, SEEK_SET);

   fread (p_buf, 1, i, fp);

   fclose(fp);

   for (j = 0; j < i; j++)
   {
      c = *(p_buf+j);

      if (c == 0x1a)
      {
         *(p_buf+j) = 0;
         break;
      }
   }
   *(p_buf+j) = 0;
   return 1;
}

/*DF-------------------------------------------------------------------------
 * PARSEPROGRAM - Compila o programa
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void ParseProgram (void)
{
   int      j, k;
   int      cmdif = 0;
   char     *pont;            // current position
   char     *pontif;          // if position
   // noif = nested if statements, noif2 se esta na linha com if
   int      fornext = 0, abrefecha = 0, noif2 = 0, noif = 0, nowhen = 0, nothen = 0, noon = 0;

   // consiste pares WHEN THEN, FOR NEXT, GOSUB RETURN, IF..THEN( )
   pont = prog = xprog;
   do
   {
      cl = prog;
      token_type = get_token();
      switch (tok)
      {
         case REM:
            find_eol();
            break;
         case ON:
            noon = 1;
            break;
         case IF:
            noif++;
            noif2 = 1;
            break;
         case WHEN:
            nowhen++;
            break;
         case THEN:
            if ((noif2 == 0 && nowhen == 0 && noon == 0) || nothen)
            {
               fprintf (stdout, "THEN without IF or WHEN");
               fflush(stdout);
               caifora(1);
            }
            nothen = 1;
            break;
         case XELSE:
            if (no_block_if)
            {
               fprintf (stdout, "IF..ELSE..ENDIF not supported");
               fflush(stdout);
               caifora(1);
            }
            if (noif == 0)
            {
               fprintf (stdout, "ELSE without IF");
               fflush(stdout);
               caifora(1);
            }
            break;
         case ENDIF:
            if (no_block_if)
            {
               fprintf (stdout, "IF..ELSE..ENDIF not supported");
               fflush(stdout);
               caifora(1);
            }
            noif--;
            if (noif < 0)
            {
               fprintf (stdout, "Unbalanced IF..ENDIF");
               fflush(stdout);
               caifora(1);
            }
            break;
         case FOR:
            fornext++;
            break;
         case NEXT:
            fornext--;
            if (fornext < 0)
            {
               fprintf (stdout, "Unbalanced FOR..NEXT");
               fflush(stdout);
               caifora(1);
            }
            break;
         case EOL:
            if ((noif2 == 1 || nowhen == 1 || noon == 1) && nothen == 0)
            {
               fprintf (stdout, "THEN expected");
               fflush(stdout);
               caifora(1);
            }
            nothen = 0;
            nowhen = 0;
            noif2 = 0;
            noon = 0;
            if (abrefecha != 0)
            {
               prog = pont;
               fprintf (stdout, "Unbalanced parentheses");
               fflush(stdout);
               caifora(1);
            }
            break;
         default:
            if (token_type == DELIMITER && *token == '(')
            {
               abrefecha++;
            }
            else
            {
               if (token_type == DELIMITER && *token == ')')
               {
                  abrefecha--;
                  if (abrefecha < 0)
                  {
                     fprintf (stdout, "Unbalanced parentheses");
                     fflush(stdout);
                     caifora(1);
                  }
               }
            }
            break;
      }
   }
   while ( tok != FINISHED);

   if (fornext)
   {
      fprintf (stdout, "Unbalanced FOR..NEXT. Unknown line number!!!");
      fflush(stdout);
      caifora(2);
   }

   if (noif && no_block_if == 0)
   {
      fprintf (stdout, "Unbalanced IF..ENDIF. Unknown line number!!!");
      fflush(stdout);
      caifora(2);
   }

   // cria todas as variaveis
   prog = xprog;
   do
   {
      cl = prog;
      token_type = get_token();

      if (token_type == COMMAND && tok == REM)
         find_eol();
      else
      {
         if (token_type == VARIABLE)
         {
            // cria o gate se nao existir; poe na lista de triggers
            j = get_ind (token);
         }
      }
   }
   while ( tok != FINISHED);

   // inicio do programa
   prog = xprog;

   // varre o programa procurando condicoes WHEN para o disparo das acoes
   do
   {
      // salva a posicao corrente do programa;
      cl = pont = prog;

      token_type = get_token();

      switch (token_type)
      {
         case COMMAND:
            switch (tok)
            {
               case REM:
                  find_eol();
                  break;
               case WHEN:
                  pontif = pont;
                  cmdif = TRUE;
                  break;
               case THEN:
                  cmdif = FALSE;
                  break;
               case AFTER:
               case NOAFTER:
                  temafter = 1;
                  break;
               case INDIRECT:
                  temindirect = 1;
                  break;
               case ON:
                  TrataOn();
                  break;
            }
            break;

         case VARIABLE:
            j = get_ind (token);
            if (gate[j].tipo == GATE)
               IncluiGates(j);

            // se esta no meio de um WHEN
            if (cmdif)
            {
               // monta uma lista de ponteiros para este gate
               if (gate[j].tipo == GATE)
               {
                  // procura uma posicao livre na lista de ativacoes
                  for (k = 0; k < ATIVACOES; k++)
                  {
                     // verifica tambem se o pointer ja' existe
                     if (gate[j].prog[k] == pontif)
                     {
                        break;
                     }
                     // se posicao live
                     if (gate[j].prog[k] == NULL)
                     {
                        gate[j].prog[k] = pontif;
                        break;
                     }
                  }
                  // se estourou lista de ativacoes
                  if (k >= ATIVACOES)
                  {
                     printf ("FATAL ERROR. Activation list is full\n\a");
                     exit (1);
                  }
               }
            }
            break;
      }
   }
   while ( tok != FINISHED);
}

/*DF-------------------------------------------------------------------------
 * ASSIGNMENT - Atribui valor a uma variavel
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void assignment (void)
{
   WIZ_MSG   msg;
   int      var;
   USHORT   rc;
   WVAR      result;
   WVAR      tempo;

   // obtem o nome da variavel
   get_token();

   if (!isalpha(*token) && *token != '@')
   {
      printf ("(%s) is not a variable",token);
      caifora(1);
   }

   // encontra o indice da variavel
   var = get_ind (token);

   // obtem o sinal de igual
   get_token();

   if (*token != '=')
   {
      printf ("Equals sign expected");
      caifora(1);
   }

   // obtem o valor a ser atribuido
   get_exp (&result);

   // se e do tipo gate
   if (gate[var].tipo == GATE)
   {
      // se tem limite
      if (gate[var].min < gate[var].max)
      {
         result = min (result, gate[var].max);
         result = max (result, gate[var].min);
      }
   }

   // verifica se tem o comando AFTER
   token_type = get_token();

   if (token_type == COMMAND && tok == AFTER)
   {
      // pega o tempo
      get_exp (&tempo);

      if (hook2 != 0)
      {
         msg.type = AFTER_MSG;
         msg.arg.Gate.Id = gate[var].id;
         msg.arg.Gate.ulSeconds = (ULONG)tempo;
         msg.arg.Gate.Type.Val = result;

         rc = Wiz5PostMsg (hook, hook2, &msg);
         if (rc != WIZ_NO_ERR)
         {
            printf ("Error %d, in PostMsg (AFTER).", rc);
            caifora(1);
         }
         // se a tarefa esta ativa, caifora. Senao, executa aqui mesmo
         return ;
      }
   }
   else
      putback();

   gate[var].valor = result;

   // se for um gate
   if (gate[var].tipo == GATE && (gate[var].wiztipo != WIZ_GT_FRMT_STRING))
   {
      rc = Wiz5PutGateVal (hook, gate[var].id, WPGV_WRITE_NOW,
                           (WIZ_GT_VAL) gate[var].valor, 0, 0);
      if (rc != WIZ_NO_ERR)
      {
         printf ("ERROR (%d). In PutGateVal, gate is (%s)",
                  rc, gate[var].nome);
         caifora (3);
      }
   }
}

/*DF-------------------------------------------------------------------------
 * PRINT - Comando PRINT
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void print(void)
{
   montastr (str1);
   fprintf (stdout, "%s", str1);
   fflush (stdout);
}

/*DF-------------------------------------------------------------------------
 * SCAN_LABELS - PROCURA TODOS OS LABELS 
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void scan_labels (void)
{
   int      loc;
   char     *temp;

   label_init();
   temp = prog;

   // se o primeiro token no arquivo e' um label
   get_token();
   if (token_type == NUMBER)
   {
      strcpy (label_table[0].name, token);
      label_table[0].p = prog;
   }

   if (tok != EOL)
      find_eol();

   do
   {
      get_token();

      if (token_type == NUMBER)
      {
         loc = get_next_label (token);
         switch (loc)
         {
            case -1:
               printf ("Label table is full\n");
               caifora (2);
               break;
            case -2:
               printf ("Duplicate label (%s)\n", token);
               caifora (2);
               break;
            default:
               break;
         }
         strcpy (label_table[loc].name, token);
         label_table[loc].p = prog;
      }
      if (tok != EOL)
         find_eol();
   }
   while (tok != FINISHED);
   prog = temp;
}

/*DF-------------------------------------------------------------------------
 * FIND_EOL - Procura o inicio da proxima linha
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void find_eol (void)
{
   if (*prog == 0x1a)
      *prog = 0;
   while (*prog != '\n' && *prog != 0)
      ++prog;
   if (*prog)
      prog++;
}

/*DF-------------------------------------------------------------------------
 * GET_NEXT_LABEL - Retorna indice da proxima posicao livre no
 *                  vetor de labe
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
int get_next_label (char *s)
{
   int   t;

   for (t = 0; t < NUM_LAB; ++t)
   {
      if (label_table[t].name[0] == 0)
         return t;
      if (!strcmp(label_table[t].name, s))
      {
         // label duplicado
         return -2;
      }
   }
   return -1;
}

/*DF-------------------------------------------------------------------------
 * FIND_LABEL - Encontra a localizacao do label
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
char *find_label (char *s)
{
   int t;
   for (t = 0; t < NUM_LAB; t++)
      if (!strcmp(label_table[t].name, s))
         return label_table[t].p;
   return '\0';
}

/*DF-------------------------------------------------------------------------
 * EXEC_GOTO - executa goto
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void exec_goto (void)
{
   char *loc;
   get_token();
   loc = find_label(token);
   if (loc == '\0')
   {
      printf ("Undefined label (%s)", token);
      caifora(1);
   }
   else
      prog = loc;

}

/*DF-------------------------------------------------------------------------
 * LABEL_INIT - Inicia o vetor que armazena os "labels"
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void label_init ()
{
   int t;
   for (t = 0; t < NUM_LAB ; ++t)
      label_table[t].name[0]='\0';
}

/*DF-------------------------------------------------------------------------
 * EXEC_IF - Executa uma declaracao SE
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void exec_if (void)
{
   WVAR  x;
   int   nested = 1;   // numero de if's aninhados
   char  *myPC;
   int   salvatrace;

   myPC = prog;
   
   get_exp(&x);

   // tem que ter THEN
   get_token();
   if (tok != THEN)
   {
      printf ("THEN expected");
      caifora(1);
   }

   // a condicao foi satisfeita, cai fora e deixa o barco rolar
   if (x)
   {
      return;
   }

   // se nao tem bloco IF ELSE ENDIF vai para a proxim linha (1.x version)
   if (no_block_if)
   {
      find_eol();
      return;
   }

   salvatrace = traceall;
   traceall = FALSE;

   // procura um ELSE para executar a partir de la ou um ENDIF
   do
   {
      if ((token_type = get_token()) == COMMAND)
      {
         if (tok == IF)
         {
            nested++;
         }
         else
         {
            if (tok == ENDIF)
            {
               // se tem if pendurado
               if (nested)
               {
                  nested--;
                  if (nested == 0)
                     break;
               }
               else
               {
                  printf ("ENDIF without block IF");
                  caifora(1);
               }

            }
            else
            {
               if (tok == XELSE)
               {
                  if (nested == 1)
                  {
                     nested = 0;
                     break;
                  }
               }
            }
         }
      }    
   }
   while (tok != FINISHED);

   if (nested)
   {
      printf ("Block IF without ENDIF");
      prog = myPC;
      caifora(1);
   }
   traceall = salvatrace;
}


/*DF-------------------------------------------------------------------------
 * EXEC_ELSE - 
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void exec_else (void)
{
   char   *myPC;
   int   nested = 1;   // esta dentro de um IF
   int   salvatrace;

   myPC = prog;

   if (no_block_if)
   {
      printf ("IF ELSE ENDIF block not supported. Update version!");
      caifora(1);
   }
   salvatrace = traceall;
   traceall = FALSE;
   do
   {
      if ((token_type = get_token()) == COMMAND)
      {
         if (tok == IF)
         {
            nested++;
         }
         else
         {
            if (tok == ENDIF)
            {
               // se tem if pendurado
               if (nested)
               {
                  nested--;
                  if (nested == 0)
                     break;
               }
               else
               {
                  printf ("ENDIF without block IF");
                  prog = myPC;
                  caifora(1);
               }

            }
         }
      }
   } while (tok != FINISHED);

   if (nested)
   {
      printf ("Block IF ELSE without ENDIF");
      prog = myPC;
      caifora(1);
   }
   traceall = salvatrace;
}


/*DF-------------------------------------------------------------------------
 * EXEC_WHEN - Executa uma declaracao WHEN
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void exec_when (void)
{
   WVAR x;
   
   get_exp(&x);

   if (x)
   {
      get_token();
      if (tok != THEN)
      {
         printf ("THEN expected");
         caifora(1);
      }
   }
   else
   {
      // se a condicao nao e' TRUE, termina a execucao
      prog = comandoend;
   }
}


/*DF-------------------------------------------------------------------------
 * EXEC_PUSH - Executa o comando push
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: PUSH EXP
 */
void exec_push(void)
{
   WVAR      i;

   if (wbstack < MAXSTACK - 1)
   {
      get_exp(&i);
      PushPop[wbstack++].valor = i;
   }
   else
   {
      fprintf (stdout, "Program stack overflow");
      fflush(stdout);
      caifora(1);
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_POP - Executa o comando pop
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: PUSH VAR|GATE
 */
void exec_pop(void)
{
   WVAR      result;
   int      var;
   USHORT   rc;

   wbstack--;

   // se tem algum valor na pilha
   if (wbstack >= 0)
   {
      get_token();

      if ((token_type == VARIABLE && *token == '$') || token_type != VARIABLE)
      {
         fprintf (stdout,"Invalid variable type");
         fflush (stdout);
         caifora(1);
      }

      var = get_ind(token);

      // nao pode ser string
      if (gate[var].tipo == GATE && (gate[var].wiztipo == WIZ_GT_FRMT_STRING))
      {
         fprintf (stdout,"Invalid gate type");
         fflush (stdout);
         caifora(1);
      }

      result = gate[var].valor = PushPop[wbstack].valor;

      // se e do tipo gate
      if (gate[var].tipo == GATE)
      {
         // se tem limite
         if (gate[var].min < gate[var].max)
         {
            result = min (result, gate[var].max);
            result = max (result, gate[var].min);
         }
         gate[var].valor = result;

         rc = Wiz5PutGateVal (hook, gate[var].id, WPGV_WRITE_NOW,
                              (WIZ_GT_VAL) gate[var].valor, 0, 0);
         if (rc != WIZ_NO_ERR)
         {
            printf ("ERROR (%d). In PutGateVal, gate is (%s)",
                     rc, gate[var].nome);
            caifora (3);
         }
      }
   }
   else
   {
      fprintf (stdout, "Program stack underflow");
      fflush(stdout);
      caifora(1);
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_FOR - Executa o loop for
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void exec_for (void)
{
   struct for_stack    i;
   WVAR                value, result;
   USHORT            rc;

   get_token();

   if (token_type != VARIABLE)
   {
      printf ("Not a variable (%s)", token);
      caifora(1);
   }
   
   i.var = get_ind (token);

   if (gate[i.var].wiztipo == WIZ_GT_FRMT_STRING)
   {
      printf ("Not a numerical variable (%s)", token);
      caifora(1);
   }

   get_token();
   if (*token != '=')
   {
      printf ("Equal sign expected");
      caifora(1);
   }

   get_exp(&value);

   result = gate[i.var].valor = value;

   if (gate[i.var].tipo == GATE)
   {
      // se tem limite
      if (gate[i.var].min < gate[i.var].max)
      {
         result = min (result, gate[i.var].max);
         result = max (result, gate[i.var].min);
      }

      gate[i.var].valor = result;

      rc = Wiz5PutGateVal (hook, gate[i.var].id, WPGV_WRITE_NOW,
                           (WIZ_GT_VAL) result, 0, 0);
      if (rc != WIZ_NO_ERR)
      {
         printf ("ERROR (%d). In PutGateVal, gate is (%s)",
                  rc, gate[i.var].nome);
         caifora (3);
      }
   }

   get_token();

   if (tok != TO)
   {
      printf ("TO expected");
      caifora(1);
   }

   get_exp(&i.target);

   // step opcional
   get_token();

   if (tok != STEP)
   {
      putback();
      i.step = 1;
   }
   else
   {
      get_exp(&i.step);
   }

   if (i.step == 0)
   {
      printf ("STEP value can not be zero");
      caifora(1);
   }

   // se for step positivo
   if (i.step > 0)
   {
      if (value <= i.target)
      {
         i.loc = prog;
         fpush(i);
      }
      else
      {
         while (tok != NEXT)
         {
            get_token();
         }
      }
   }
   else
   {
      if (value >= i.target)
      {
         i.loc = prog;
         fpush(i);
      }
      else
      {
         while (tok != NEXT)
         {
               get_token();
         }
      }
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_NEXT - Executa a declaracao NEXT
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */

void exec_next (void)
{
   struct for_stack  i;
   USHORT            rc;
   WVAR               result;

   i = forpop();

   result = gate[i.var].valor += i.step;

   if (gate[i.var].tipo == GATE)
   {
      if (gate[i.var].wiztipo != WIZ_GT_FRMT_STRING)
      {
         // se tem limite
         if (gate[i.var].min < gate[i.var].max)
         {
            result = min (result, gate[i.var].max);
            result = max (result, gate[i.var].min);
         }

         gate[i.var].valor = result;

         rc = Wiz5PutGateVal (hook, gate[i.var].id, WPGV_WRITE_NOW,
                              (WIZ_GT_VAL) gate[i.var].valor, 0, 0);
         if (rc != WIZ_NO_ERR)
         {
            printf ("ERROR (%d). In PutGateVal, gate is (%s)",
                     rc, gate[i.var].nome);
            caifora (3);
         }
      }
   }

   if (i.step > 0)
   {
      if (gate[i.var].valor > i.target)
         return;
   }
   else
   {
      if (gate[i.var].valor < i.target)
         return;
   }

   fpush(i);
   prog = i.loc;
}

/*DF-------------------------------------------------------------------------
 * EXEC_EXITFOR - Executa a declaracao EXITFOR
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void exec_exitfor (void)
{
   int      nested = 1;
   int      salvatrace;
   char      *salvapc;

   salvapc = prog;

   forpop();

   salvatrace = traceall;
   while (tok != FINISHED)
   {
      get_token();

      switch (tok)
      {
         case FOR:
            nested++;
            break;

         case NEXT:
            nested--;
            // encontrou o fim
            if (nested == 0)
            {
               traceall = salvatrace;
               return;
            }
            break;
      }
   }
   traceall = salvatrace;
   prog = salvapc;
   fprintf (stdout, "EXITFOR without NEXT");
   fflush  (stdout);
   caifora (1);
}


/*DF-------------------------------------------------------------------------
 * GPUSH - Empurra a funcao para a pilha FOR
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void fpush (struct for_stack i)
{
   if (ftos > FOR_NEST)
   {
      printf ("too many nested FOR loops");
      caifora(1);
   }

   fstack[ftos]=i;
   ftos++;

}
/*DF-------------------------------------------------------------------------
 * FORPOP - 
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
struct for_stack forpop (void)
{
   ftos--;
   if (ftos < 0)
   {
      printf ("NEXT without FOR");
      caifora(1);
   }
   return (fstack[ftos]);

}
/*DF-------------------------------------------------------------------------
 * INPUT - Executa o comando input
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void input (void)
{
   int       var;
   float      i;

   get_token();
   if (token_type == QUOTE)
   {
      fprintf (stdout, "%s", token);
      fflush (stdout);

      get_token();
      if (*token != ',')
      {
         printf ("Sintax error. comma sign expected");
         caifora(1);
      }
      get_token();
   }
   else
   {
      fprintf (stdout ,"%s", "? ");
      fflush (stdout);
   }

   var = get_ind(token);

   fscanf(stdin, "%f", &i);

   gate[var].valor = (WVAR)i;
}

/*DF-------------------------------------------------------------------------
 * GOSUB - Executa GOSUB
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void gosub (void)
{
   char *loc;

   get_token();
   loc = find_label(token);
   if (loc == '\0')
   {
      printf ("Undefined label (%s)", token);
      caifora(1);
   }
   else
   {
      gpush(prog);
      prog = loc;
   }
}
/*DF-------------------------------------------------------------------------
 * GRETURN - 
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void greturn (void)
{
   prog = gpop();
}

/*DF-------------------------------------------------------------------------
 * GPUSH - 
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void gpush (CHAR *s)
{
   gtos++;

   if (gtos == SUB_NEST)
   {
      printf ("too many nested GOSUBs");
      caifora (1);
   }
   gstack[gtos]=s;
}

/*DF-------------------------------------------------------------------------
 * GPOP - Retira a funcao da pilha GOSUB
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
      
char *gpop (void)
{
   if (gtos == 0)
   {
      printf ("RETURN without GOSUB");
      caifora(1);
   }
   
   return (gstack[gtos--]);
}

/*DF-------------------------------------------------------------------------
 * GET_EXP - Analisador de expressoes
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void get_exp (WVAR *result)
{
   get_token();
   if (!*token)
   {
      printf ("no expression present");
      caifora(1);
   }
   expOR (result);
   putback ();
}

/*DF-------------------------------------------------------------------------
 * EXPOR - Operando OR logico
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
static void expOR(WVAR *result)
{
   WVAR     hold;

   expAND (result);
   while (tok == OR)
   {
      get_token();
      expAND (&hold);
      *result = (int) *result || (int) hold;
   }
}

// AND
static void expAND(WVAR *result)
{
   WVAR     hold;

   expNOT (result);
   while (tok == AND)
   {
      get_token();
      expNOT (&hold);
      *result = (int) *result && (int) hold;
   }
}

/*DF-------------------------------------------------------------------------
 * EXPNOT - Expressao NOT logico
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
static void expNOT(WVAR *result)
{
   int   exec;

   if (tok == NOT)
   {
      exec = TRUE;
      get_token();
   }
   else 
      exec = FALSE;

   expREL(result);
   
   if (exec)
      *result = (!((int) *result));
}

/*DF-------------------------------------------------------------------------
 * EXPREL - Operadores relacionais
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
static void expREL(WVAR *result)
{
   int      i;
   int      cond;
   WVAR     hold;

   expBXOR (result);

   // procura operador relacional
   for (i = 0; tabrel[i].val; i++)
   {
      if (!(strcmp(token, tabrel[i].txt)))
         break;
   }
   
   if (tabrel[i].val != 0)
   {
      get_token();
      expBXOR (&hold);

      cond = 0;

      switch (tabrel[i].val)
      {
         case MENOR :
            cond = (*result < hold);
            break;
         case MAIOR :
            cond = (*result > hold);
            break;
         case IGUAL :
            cond = (*result == hold);
            break;
         case DIFERENTE :
            cond = (*result != hold);
            break;
         case MAIORIGUAL :
            cond = (*result >= hold);
            break;
         case MENORIGUAL :
            cond = (*result <= hold);
            break;
      }
      *result = cond;
   }
}

/*DF-------------------------------------------------------------------------
 * EXPBXOR - Expressao XOR
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
static void expBXOR (WVAR *result)
{
   WVAR     hold;

   expBOR (result);
   while (tok == XOR)
   {
      get_token();
      expBOR (&hold);
      *result = ((int) *result) ^ ((int) hold);
   }
}

/*DF-------------------------------------------------------------------------
 * EXPBOR - Bitwise OR
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
static void expBOR (WVAR *result)
{
   WVAR     hold;

   expBAND (result);
   while (!strcmp (token, "|"))
   {
      get_token();
      expBAND (&hold);
      *result = ((int) *result) | ((int) hold);
   }
}

/*DF-------------------------------------------------------------------------
 * EXPBAND - Bitwise AND
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
static void expBAND (WVAR *result)
{
   WVAR     hold;

   expSHIFTL (result);
   while (!strcmp (token, "&"))
   {
      get_token();
      expSHIFTL (&hold);
      *result = ((int) *result) & ((int) hold);
   }
}

/*DF-------------------------------------------------------------------------
 * EXPSHIFTL - Shift left
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
static void expSHIFTL (WVAR *result)
{
   WVAR     hold;

   expSHIFTR (result);
   while (!strcmp (token, "<<"))
   {
      get_token();
      expSHIFTR (&hold);
      *result = ((int) *result) << ((int) hold);
   }
}

/*DF-------------------------------------------------------------------------
 * EXPSHIFTR - Shift right
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
static void expSHIFTR (WVAR *result)
{
   WVAR     hold;

   expMIN (result);
   while (!strcmp (token, ">>"))
   {
      get_token();
      expMIN (&hold);
      *result = ((int) *result) >> ((int) hold);
   }
}

/*DF-------------------------------------------------------------------------
 * EXPMIN - Expressao MIN
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
static void expMIN (WVAR *result)
{
   WVAR     hold;

   expMAX (result);

   while (tok == MIN)
   {
      get_token();
      expMAX (&hold);
      *result = min (*result, hold);
   }
}

/*DF-------------------------------------------------------------------------
 * EXPMAX - Expressao MAX
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
static void expMAX (WVAR *result)
{
   WVAR     hold;

   level2 (result);

   while (tok == MAX)
   {
      get_token();
      level2 (&hold);
      *result = max (*result, hold);
   }
}

/*DF-------------------------------------------------------------------------
 * LEVEL2 - soma ou subtrai dois termos
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
static void level2(WVAR *result)
{
   char     op;
   WVAR     hold;

   level3 (result);
   while ((op = *token) == '+' || op == '-')
   {
      get_token();
      level3 (&hold);
      arith (op, result, &hold);
   }
}

/*DF-------------------------------------------------------------------------
 * LEVEL3 - Multiplica ou divide dois fatores
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
static void level3 (WVAR *result)
{
   char     op;
   WVAR     hold;

   level4 (result);
   while ((op = *token) == '/' || op == '*' || op == '%')
   {
      get_token();
      level4 (&hold);
      arith (op, result, &hold);
   }
}

/*DF-------------------------------------------------------------------------
 * LEVEL4 - Processa expoente inteiro
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
static void level4 (WVAR *result)
{
   WVAR     hold;

   level5 (result);
   if (*token == '^')
   {
      get_token();
      level4 (&hold);
      arith ('^', result, &hold);
   }
}

/*DF-------------------------------------------------------------------------
 * LEVEL5 - Operador unario + ou -
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
static void level5 (WVAR *result)
{
   char     op;

   op = 0;
   if (token_type == DELIMITER && *token == '+' ||
                                  *token == '-' ||
                                  *token == '~')
   {
      op = *token;
      get_token();
   }
   level55 (result);
   if (op)
      unary (op, result);
}

/*DF-------------------------------------------------------------------------
 * LEVEL55 - Funcoes da linguagem
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
static void level55 (WVAR *result)
{
   int   func, i;

   for (i = 0, func = -1; funcoes[i].cod; i++)
   {
      if (!(strcmp (token, funcoes[i].func)))
      {
         func = funcoes[i].cod;
         get_token();
         break;
      }
   }
   level6 (result);
   if (func != -1)
      ExecutaFuncoes (func, result);
}


/*DF-------------------------------------------------------------------------
 * LEVEL6 - Processa expressao entre parenteses
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
static void level6 (WVAR *result)
{
   if ((*token == '(') && (token_type == DELIMITER))
   {
      get_token();
      expOR (result);
      if (*token != ')')
      {
         printf ("unbalanced parentheses");
         caifora(1);
      }
      get_token();
   }
   else
      primitive (result);
}

/*DF-------------------------------------------------------------------------
 * PRIMITIVE - Processa valor ou variavel
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
static void primitive (WVAR *result)
{
   int   var;

   switch (token_type)
   {
      case VARIABLE:
         var = get_ind (token);
         *result = gate[var].valor;
         get_token();
         break;

      case NUMBER:
         *result = (WVAR) atof (token);
         get_token();
         break;

      default:
         printf ("(%s) is not a number or variable", token);
         caifora(1);
         break;
   }
}

/*DF-------------------------------------------------------------------------
 * ARITH - Executa operacoes matematicas
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
static void arith (char o, WVAR *r, WVAR *h)
{
   switch (o)
   {
      case '-':
         *r = *r - *h;
         break;
      case '+':
         *r = *r + *h;
         break;
      case '/':
         if (*h)
            *r = *r / *h;
         else
            *r = 0;
         break;
      case '*':
         *r = *r * *h;
         break;
      case '%':
         *r = (WVAR) ((int)*r % (int)*h);
         break;
      case '^':
         *r = pow (*r , *h);
         break;
   }
}

/*DF-------------------------------------------------------------------------
 * UNARY - 
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
static void unary (char o, WVAR *r)
{
   if (o == '-')
      *r = -(*r);
   else 
      if (o == '~')
         *r = ~((int)*r);
}

/*DF-------------------------------------------------------------------------
 * GET_IND - Retorna o indice da variavel
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
int get_ind (char *nome)
{
   int      inicio, fim, meio, achou, i;

   if (*nome == '$')
      return getindstr(nome);

   if (parsing)
   {
      for (i = 0; i < NUMVARS; i++)
      {
         if (!strcmp (nome, gate[i].nome))
         {
            // achou
            return i;
         }
      }
   }
   else
   {
      // faz a pesquisa binaria para localizar o gate
      inicio = 0;
      fim = totalvars - 1;
      while (inicio <= fim)
      {
         meio = (inicio + fim) / 2;
         achou = strcmp (nome, gate[meio].nome);
         if (achou == 0)
            return meio;
         if (achou < 0)
            fim = meio - 1;
         else
            inicio = meio + 1;
      }
   }

   // se nao existe, cria a encrenca !!!
   return cria_var(nome);
}

/*DF-------------------------------------------------------------------------
 * GETINDSTR - Obtem o inidce da variavel string
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
int getindstr (char *nome)
{
   int      i;

   for (i = 0; i < totalstrings; i++)
   {
      if (!strcmp (nome, str[i].nome))
      {
         // achou

         if (i == _vartime  || i == _vardate ||
             i == _vardias  || i == _varmess || i == _varanos ||
             i   == _varhoras || i == _varmins || i == _varsegs)
            updatesysvar();

         return i;
      }
   }
   return (cria_var_str(nome));
}

/*DF-------------------------------------------------------------------------
 * GET_TOKEN - Obtem proximo token
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
int get_token (void)
{
   char  *temp, *stemp, c;
   int   tam, i, achou = 0;
   int   ts;

   token_type = 0;
   tok = 0;
   temp = token;

   // fim do arquivo
   if (*prog == '\0')
   {
      *token = 0;
      tok = FINISHED;
      return (token_type = DELIMITER);
   }

   // salta espacos em branco
   while (iswhite(*prog))
   {
      ++prog;
   }

   // cr lf
   if (*prog == '\r')
   {
      ++prog;
      ++prog;
      tok = EOL;
      *token = '\r';
      token[1] = '\n';
      token[2] = '\0';
      return (token_type = DELIMITER);
   }

   // delimitador
   if (strchr (SIMB1, *prog))
   {
      *temp++ = *prog++;
      if (strchr (SIMB2, *prog))
      {
         *temp++ = *prog;
         *temp = 0;

         // procura delimitador valido
         for (i = 0, achou = FALSE; delim[i].str; i++)
         {
            // se achou
            if (!(strcmp (token, delim[i].str)))
            {
               achou = TRUE;
               prog++;
               break;
            }
         }
      }
      if (!achou)
      {
         token[1] = 0;
      }
      return (token_type = DELIMITER);
   }

   // cadeia de caracteres entre aspas
   if (*prog == '"')
   {
      ts = 0;
      prog++;
      while (*prog != '"' && *prog != '\r' && ts < 128)
      {
         c = *prog;

         // cadeia especial
         if (c == '\\')
         {
            prog++;
            switch (*prog)
            {
               // nestes casos, o caracter e' o proprio
               case '"':
               case '\\':
                  break;

               // troca a sequencia
               case 'n':
               case 'N':
                  c = '\n';
                  break;
               case 't':
               case 'T':
                  c = '\t';
                  break;
               case 'a':
               case 'A':
                  c = '\a';
                  break;
               case 'r':
               case 'R':
                  c = '\r';
                  break;
               default:
                  printf ("invalid use of character (\\)");
                  caifora(1);
                  break;
            }
         }
         *temp++ = c;
         prog++;
         ts++;
      }
      if (*prog == '\r')
      {
         printf ("missing string termination character (\")");
         caifora(1);
      }
      if (ts >= 128)
      {
         printf ("string too big");
         caifora(1);
      }
      prog++;
      *temp = 0;
      return (token_type = QUOTE);
   }

   // numero
   if (isdigit (*prog))
   {
      ts = 0;
      while (!isdelim(*prog) && ts < 128)
      {
         *temp++ = *prog++;
         ts++;
      }
      *temp = 0;
      return (token_type = NUMBER);
   }

   // variavel, gate ou comando
   if (isalpha(*prog) || *prog == '@' || *prog == '$')
   {
      tam = 0;
      stemp = temp;
      while (!isdelim(*prog))
      {
         *temp++ = *prog++;
         tam++;
         if (tam > 47)
         {
            printf ("ERROR. Variable name too big (%s)", stemp);
            caifora (1);
         }
      }
      token_type = STRING;
   }
   *temp = 0;

   // verifica se a string e' um comando ou uma variavel
   if (token_type == STRING)
   {
      tok = look_up (token);  // converte para representacao interna
      if (!tok)
         token_type = VARIABLE;
      else 
         token_type = COMMAND;
   }
   if (token_type == VARIABLE)
      strupr (token);
   if (token_type == 0)
   {
      {
         char buf[20];
         memcpy (buf, prog, 20);
         buf[19] = 0;
         printf ("Invalid token (%s)", buf);
         caifora(1);
      }
   }
   return token_type;
}

/*DF-------------------------------------------------------------------------
 * PUTBACK - Retorna token
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void putback(void)
{
   char  *t;

   t = token;

   for (; *t; t++)
      prog--;
}

/*DF-------------------------------------------------------------------------
 * LOOK_UP - Verifica se token e' comando
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
int look_up (char *s)
{
   int   i;
   char  *p;
   int   ts;

   ts = strlen (s);
   // converte para minuscula
   p = s;
   strlwr (p);

   // verifica se o token esta na tabela
   for (i = 0; *table[i].command; i++)
   {
      // se tamnhos iguais
      if (ts == table[i].lencmd)
      {
         if (!strcmp (table[i].command, s))
            return table[i].tok;
      }
   }
   // comando desconhecido
   return 0;
}

/*DF-------------------------------------------------------------------------
 * ISDELIM - Verifica se e' delimitador
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
int isdelim (char c)
{
   if (strchr (SIMB1, c) || c == 9 || c == '\r' || c == 0)
      return 1;
   return 0;
}

/*DF-------------------------------------------------------------------------
 * ISWHITE - Verifica se caracter e' espaco
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
int iswhite (char c)
{
   if (c == ' ' || c == '\t')
      return 1;
   return 0;
}


/*DF-------------------------------------------------------------------------
 * CRIA_VAR - Cria uma variavel DUMMY ou GATE
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
int cria_var (char *nome)
{
   int         j;
   WIZ_GT_VAL  gateval;
   ULONG       seg;
   USHORT      mseg, rc;
   ULONG       formato;

   // posicao livre na tabela
   j = totalvars++;

   if (j < NUMVARS)
   {
      strupr (nome);

      // cria a variavel numerica
      strcpy (gate[j].nome, nome);
      gate[j].valor = 0;
      gate[j].tipo = DUMMY;

      // se for gate (de verdade)
      if (*nome == '@')
      {
         rc = Wiz5GetGateId (hook, nome+1, &gate[j].id);
         if (rc != WIZ_NO_ERR)
         {
            printf ("FATAL ERROR. Gate not found (%s)", nome);
            caifora (1);
         }
         // verifica o tipo do gate
         rc = Wiz5GetGateFormat (hook, gate[j].id, &formato);

         gate[j].wiztipo = formato;

         if (formato == WIZ_GT_FRMT_STRING)
         {
            if (!parsing)
            {
    printf ("String gate (%s) must be used in string functions", nome);
               caifora (1);
            }
            return 0;
         }
         rc = Wiz5GetGateVal (hook, WGGV_CURRENT, gate[j].id,
                              &gateval, &seg, &mseg);
         if (rc != WIZ_NO_ERR)
         {
            fprintf (stdout, "ERROR (%d). In GetGateVal, gate is (%s)\n",
                        rc, nome);
            gateval = 0;
         }
         gate[j].tipo = GATE;
         gate[j].valor = (WVAR) gateval;
         rc = Wiz5GetGateLimits (hook, gate[j].id,
                                       &gate[j].max,
                                       &gate[j].min);
      }
      return j;
   }
   printf ("ERROR. Gate table is full");
   caifora(1);
   return (0);
}

/*DF-------------------------------------------------------------------------
 * CRIA_VAR_STR - Cria variavel string interna
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
int cria_var_str (char *nome)
{
   int      j;

   j = totalstrings++;

   if (j < MAXSTRINGS)
   {
      strupr (nome);

      strcpy (str[j].nome, nome);
      str[j].valor[0] = 0;

      return j;
   }
   printf ("ERROR. String table is full");
   caifora(1);
   return (0);
}

/*DF-------------------------------------------------------------------------
 * CAIFORA - SHUTDOWN
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void caifora (int codigo)
{
   int      linenumber = 0;
   char     l[512];
   int      j;
   char     *mcl;

   if (codigo != 99 && codigo != 3)
      Wiz5RmClient (hook);

   if (codigo == 99)
   {
      free (p_buf);
      exit (codigo);
   }
   // exibe a linha do programa
   if (codigo == 1 || codigo == 3)
   {
      // calcula o numero da linha
      for (mcl = xprog, linenumber = 1 ; ;mcl++)
      {
         if (mcl == cl)
            break;

         if (*mcl == '\r')
            linenumber++;

         if (*mcl == 0)
         {
            linenumber = -1;
            break;
         }
      }

      printf (". Line %d\n", linenumber);

      // inicio da linha
      mcl = cl;

      // mostra a linha
      for (j = 0; *mcl != '\r' && *mcl && j < 511; j++)
      {
         l[j] = *mcl++;
      }
      l[j] = 0;
      printf ("%s\n",l);
   }
   if (codigo != 3)
      exit (codigo);
}

/*DF-------------------------------------------------------------------------
 * INCLUIGATES - Inclui gates na gatelist
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void IncluiGates (int gt)
{
   int      i;

   // procura o gate na lista
   for (i = 0; i < totalgates; i++)
   {
      // ja existe, cai fora
      if (gatelist[i] == gate[gt].id)
         return ;
   }
   gatelist[totalgates] = gate[gt].id;
   totalgates++;
}

/*DF-------------------------------------------------------------------------
 * AGUARDAEVENTO - 
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void AguardaEvento (void)
{
   USHORT      rc;
   WIZ_MSG     msg;
   WIZ_GT_VAL  valor;
   WIZ_GT_ID   id;
   int         j, i;

   rc = Wiz5WaitMsg(hook, &msg, 120000);

   if (debug & DEBUG_MESSAGES)
   {
      fprintf (stdout, "RecMsg (%s)\n", RetMsgName(msg.type));
      fflush (stdout);
   }

   inrun = (double)clock() - inrun;
   TempoNoAr += inrun;
   inrun = clock();

   if (protegido)
   {
      // se deu 2 horas, cai fora
      if (TempoNoAr >= MAXHORAS)
      {
         printf ("SCRIPT - Demo mode, max 2 hours. Shutdown\n");
         caifora(99);
      }
   }

   if (rc == WIZERR_TIMEOUT)
      return ;

   if (rc != WIZ_MESSAGE_OK)
   {
      if (rc != WIZ_SHUT_DOWN)
         printf ("FATAL ERROR. Error %d in WaitMsg\n", rc);
      Wiz5RmClient(hook);
      free (p_buf);
      printf ("SCRIPT - Normal shutdown\n");
      exit(0);
   }

   switch (msg.type)
   {
     case WIZ_GATE_VAL:
         valor = msg.arg.Gate.Type.Val;
         id = msg.arg.Gate.Id;

         if (debug & DEBUG_GATES)
         {
            fprintf (stdout, "GateId %d, value %g, Sec %ld, msec %d\n", id, valor, msg.arg.Gate.ulSeconds,msg.arg.Gate.usMiliseconds);
            fflush (stdout);
         }

         // atualiza o valor na base de dados interna;
         for (j = 0; j < totalvars; j++)
         {
            if (gate[j].tipo == GATE)
            {
               if (gate[j].id == id)
               {
                  gate[j].valor = valor;
                  break;
               }
            }
         }

         if (j < totalvars)
         {
            // verifica se esta variavel e' um trigger
            for (i = 0; i < ATIVACOES && gate[j].prog[i] != NULL; i++)
            {
               prog = gate[j].prog[i];
               ExecutaLinha();
            }
         }

         // executa o comando indirect, se existir um
         if (temindirect)
         {
            for (i = 0; i < NUMINDIRECT; i++)
            {
               if (tabind[i].g2 == id)
               {
                  // o gate da esquerda mudou de valor, altera o da direita
                  rc = Wiz5PutGateVal (hook, tabind[i].g1, WPGV_WRITE_NOW,
                                       valor, 0,0);
                  if (rc != WIZ_NO_ERR)
                  {
                     printf ("Error %d in PutGateVal\n", rc);
                     caifora (3);
                  }
                  break;
               }
            }
         }
     break;

      case GTI_USER_MSG:
         exec_recmsg (msg.arg.Buf.Ptr);
         break;

      case WIZ_ALERT_MSG:
      case WIZ_ALERT_LAST_MSG:
         if (alertsupportactive)
            TrataAlert(&msg);
         break;

      case WIZ_ALERT_UNACK:
         TrataAlert(&msg);
         break;

     case WIZ_ALERT_END_OPEN:
        alertsupportactive = 1;
        break;


      // mudou alguma coisa na definicao dos gates
      case WIZ_GATE_DEF_MSG:
         switch (msg.arg.Gate.Type.Cause)
         {
            case DEFINITION_DELETED:
            case DEFINITION_DELETEALL:
               // se deletou um gate que estava em uso
               fprintf (stdout, "\aWARNING: Gate in use in this program was");
               fprintf (stdout, " deleted!!!. ID is (%d)\a\n",msg.arg.Gate.Id);
               fflush(stdout);
               break;

            case DEFINITION_CHANGED:
               // procura o gate que mudou e atualiza limites
               for (j = 0; j < totalvars; j++)
               {
                  if (gate[j].id == msg.arg.Gate.Id)
                  {
                     rc = Wiz5GetGateLimits (hook, gate[j].id,
                                                   &gate[j].max,
                                                   &gate[j].min);
                     return;
                  }
               }
               fprintf (stdout,"WARNING: Gate definition changed Error #1\n");
               fflush (stdout);
               break;

            default:
               break;
         }
         break;

     default:
         // printf ("recebeu msg nao reconhecida (%d)\n",msg.type);
      break;
   }
}

/*DF-------------------------------------------------------------------------
 * EXECUTALINHA - Executa trecho do programa
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */    
void ExecutaLinha (void)
{
   char     l[512], *mcl;
   int      j;

   do
   {
      cl = prog;

      // mostrar a linha que vai ser executada
      if (traceall)
      {
         mcl = prog;
         for (j = 0; *mcl != '\r' && *mcl != '\n' && *mcl && j < 511; j++)
         {
            l[j] = *mcl++;
         }
         l[j] = 0;
         if (l[0] != '\n' && l[0] != '\r' && l[0])
         {
            fprintf (stdout, "%s\n",l);
            fflush (stdout);
         }
      }

      token_type = get_token();

      // verifica se e'uma atribuicao
      if (token_type == VARIABLE)
      {
         // devolve a dita cuja
         putback();
         // deve ser declaracao de atribuicao
         assignment();
      }
      else
      {
         // deve ser um comando
         switch (tok)
         {
            case WHEN:
               exec_when ();
               break;
            case IF:
               exec_if ();
               break;

            case XELSE:
               exec_else ();
               break;

            case ENDIF:
               if (no_block_if)
               {
                  fprintf (stdout, "Block IF ELSE ENDIF not supported. Update version");
                  caifora(1);
               }
               break;

            case GOTO:
               exec_goto ();
               break;

            case END:
               return ;

            case PUSH:
               exec_push();
               break;

            case POP:
               exec_pop();
               break;

            case PRINT:
               print ();
               break;
            case FOR:
               exec_for ();
               break;
            case NEXT:
               exec_next ();
               break;
            case EXITFOR:
               exec_exitfor ();
               break;
            case GOSUB:
               gosub ();
               break;
            case RETURN:
               greturn ();
               break;
            case MACRO:
               exec_macro();
               break;
            case NEWADDRESS:
               exec_newaddress();
               break;
            case BEEP:
               exec_beep();
               break;
            case NOBEEP:
               exec_nobeep();
               break;
            case TRACEALL:
               traceall = TRUE;
               break;
            case NOTRACE:
               traceall = FALSE;
               break;
            case REM:
               find_eol();
               break;
            case COPYSTR:
               copystr();
               break;
            case COMPSTR:
               compstr();
               break;
            case STRLEN:
               exec_strlen();
               break;
            case OPEN:
               exec_open();
               break;
            case CLOSE:
               exec_close();
               break;
            case FLUSH:
               exec_flush();
               break;
            case RENAME:
               exec_rename();
               break;
            case DELETA:
               exec_delete();
               break;
            case READ:
               exec_read();
               break;
            case WRITE:
               exec_write();
               break;
            case SHELL:
               exec_shell();
               break;
            case VPTITLE:
               exec_vptitle();
               break;
            case VPSHOW:
               exec_vpshow();
               break;
            case VPHIDE:
               exec_vphide();
               break;
            case VPMIN:
               exec_vpmin();
               break;
            case VPMAX:
               exec_vpmax();
               break;
            case VPRESTORE:
               exec_vprestore();
               break;
            case VPSWITCH:
               exec_vpswitch();
               break;
            case VPOPEN:
               exec_vpopen();
               break;
            case VPCLOSE:
               exec_vpclose();
               break;

            case VPSIZE:
               exec_vpsize();
               break;
            case VPMOVE:
               exec_vpmove();
               break;
            case VPSIZEMOVE:
               exec_vpsizemove();
               break;
            case VPQUERY:
               exec_vpquery();
               break;

            case RLOAD:
               exec_rload();
               break;
            case RSAVE:
               exec_rsave();
               break;

            case ZONE:
               exec_zone();
               break;
            case WAIT:
               exec_wait();
               break;
            case GETUSER:
               exec_getusername();
               break;
            case GETSERNUM:
               exec_getsernum();
               break;
            case TOUPPER:
               exec_toupper();
               break;
            case TOLOWER:
               exec_tolower();
               break;
            case MID:
               exec_mid();
               break;
            case STRCAT:
               exec_strcat();
               break;
            case STARTALERT:
               exec_startalert();
               break;
            case STAMPALERT:
               exec_stampalert();
               break;
            case SETALERTTEXT:
               exec_setalerttext();
               break;
            case EXIT:
               Wiz5RmClient (hook);
               free (p_buf);
               exit (0);
               break;
            case SHOWLAYER:
               exec_showlayer();
               break;
            case LAYERSTATUS:
               exec_layerstatus();
               break;
            case HIDELAYER:
               exec_hidelayer();
               break;
            case RESTORELAYER:
               exec_restorelayer();
               break;
            case INDIRECT:
               exec_indirect();
               break;
            case MKDIR:
               exec_mkdir();
               break;
            case RMDIR:
               exec_rmdir();
               break;
            case CHDIR:
               exec_chdir();
               break;
            case INPUT:
               input ();
               break;
            case STR:
               exec_str ();
               break;
            case VAL:
               exec_val ();
               break;
            case LOGIN:
               exec_login ();
               break;
            case VERIFYUSER:
               exec_verifyuser ();
               break;
            case GETBKPMODE:
               exec_getbkpmode ();
               break;
            case SETBKPMODE:
               exec_setbkpmode ();
               break;

            case SETBIT:
               exec_setbit();
               break;
            case RESETBIT:
               exec_resetbit();
               break;
            case TOGGLEBIT:
               exec_togglebit();
               break;
            case NOAFTER:
               exec_noafter();
               break;
            case READGATE:
               exec_readgate();
               break;
            case READBLOCK:
               exec_readblock();
               break;
            case RELOADMACROS:
               exec_reloadmacros();
               break;
            case SIMULATE:
               exec_simulate();
               break;
            case SENDMSG:
               exec_sendmsg();
               break;
            case ON:
               find_eol();
               break;
            case EXIST:
               exec_exist();
               break;

            case GETNETCFG:
               exec_GetNetCfg();
               break;
            case GETSTATION:
               exec_GetStation();
               break;

            case MBOX:
               exec_msgbox();
               break;
            case PLAY:
               exec_play();
               break;
            case CONSOLETITLE:
               execconsoletitle();
               break;
				case DECIMALPOINT:
					decimalpoint();
         }
      }
   }
   while ( tok != FINISHED);
}

/*DF-------------------------------------------------------------------------
 * BEEPTASK - Tarefa da buzina
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void BeepTask (void * args)
{
   for (;;)
   {
#ifdef WIN32
      Sleep (timeoff);
#else
      DosSleep (timeoff);
#endif

#ifdef WIN32
      if (frequencia >= 40L && frequencia <= 8000L)
         Beep (frequencia, timeon);
      else
         Sleep (timeon);
#else
      if (frequencia >= 40L && frequencia <= 8000L)
         DosBeep (frequencia, timeon);
      else
         DosSleep (timeon);
#endif
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_MACRO - Execucao de uma macro
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void exec_macro (void)
{
   USHORT      rc;

   montastr (str1);

   rc = Wiz5RunMacroByName (hook, str1);

   if (rc != WIZ_NO_ERR)
      printf ("Error %d while executing macro (%s)\n", rc, token);
}

/*DF-------------------------------------------------------------------------
 * EXEC_NEWADDRESS - Executa comando newaddress
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void exec_newaddress (void)
{
   USHORT      rc;
   WIZ_GT_DEF  gatedef;
   WIZ_GT_ADDR oldaddr;
   int         id;

   // pega o nome do gate
   token_type = get_token();

   if (token_type != VARIABLE)
   {
      printf ("ERROR. Invalid gate name in command address (%s)\n", token);
      find_eol();
      return ;
   }

   id = get_ind(token);

   if (gate[id].tipo != GATE)
   {
      printf ("ERROR. (%s) is not a gate in command address\n", token);
      find_eol();
      return ;
   }

   rc = Wiz5GetGateDef (hook, gate[id].id, &gatedef);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Gate not found while changing address (%s)", token);
      find_eol();
      return ;
   }
   if (gatedef.sourceType != GATESRC_PLC)
   {
      printf ("Gate (%s) must be PLC in order to change address", token);
      find_eol();
      return ;
   }
#ifdef WPARSE
   // parse new address
   rc = Wiz5ParseGate (hook, gatedef.source.plc.vpi,
                              action[i].endereco,
                     (gatedef.formatType == WIZ_GT_FRMT_DIGITAL) ? 1 : 0,
                              1,  // R/W mode
                              gatedef.formatType);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Invalid address (%s) for gate (%s).\n",
         action[i].endereco, gatedef.szName);
      find_eol();
      return ;
   }
#endif
   // pega o endereco
   montastr (str1);
   strcpy (oldaddr, gatedef.source.plc.szAddress);
   strcpy (gatedef.source.plc.szAddress, str1);

   rc = Wiz5ChangeGateDef (hook, gate[id].id, &gatedef);

   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d while changing gate definition of %s\n",rc,gate[id].nome);
      strcpy (gatedef.source.plc.szAddress, oldaddr);
      rc = Wiz5ChangeGateDef (hook, gate[id].id, &gatedef);
      if (rc != WIZ_NO_ERR)
      {
         printf ("Error %d while restoring gate address\n",rc);
         find_eol();
         return ;
      }
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_BEEP - Executa comando BEEP
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void exec_beep (void)
{
   WVAR     valor;

   get_exp (&valor);
   frequencia = (ULONG) valor;
   get_exp (&valor);
   timeon     = (ULONG) valor;
   get_exp (&valor);
   timeoff    = (ULONG) valor;
}

/*DF-------------------------------------------------------------------------
 * EXEC_NOBEEP - Cala a porra da buzina
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void exec_nobeep (void)
{
   frequencia = 0;
}


/*DF-------------------------------------------------------------------------
 * COPYSTR - copy string
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: COPYSTR destino, origem
*/
void copystr (void)
{
   USHORT      rc;
   WIZ_GT_ID   idd;
   int         vard;
   int         destino;
   char        dest[81];
   int         caso;    // 0.  gate <- var
                        // 1.  gate <- gate
                        // 2.  gate <- lit
                        // 3.  var  <- var
                        // 4.  var  <- gate
                        // 5.  var  <- lit


   // destino
   get_token ();

   // o destino deve ser um gate ou uma variavel
   if (token_type != VARIABLE)
   {
      printf ("Destination string must be GATE ou VARIABLE");
      caifora(3);
      find_eol();
      return ;
   }

   strcpy (dest, token);

   get_token();
   if (*token != ',')
   {
      printf ("comma sign expected");
      caifora(3);
      find_eol();
      return ;
   }
   destino = token_type;

   // origem
   montastr(str1);

   // de um para o outro , do outro para o um
   switch (*dest)
   {
      // gate
      case '@':
         caso = 2;
         break;
      // variavel
      case '$':
          caso = 5;
          break;
      default:
         printf ("Invalid destination variable name (%s)", destino);
         caifora(3);
         find_eol();
         return ;
   }

   switch (caso)
   {
      case 2:
         rc = Wiz5GetGateId (hook, dest+1, &idd);
         if (rc != WIZ_NO_ERR)
         {
            printf ("Gate not found (%s)", dest);
            caifora(3);
            return ;
         }
         rc = Wiz5PutGateStr (hook, idd, WPGV_WRITE_NOW, str1, 0, 0);
         if (rc != WIZ_NO_ERR)
         {
            printf ("Error while writting in string gate (%s)", dest);
            caifora(3);
            return ;
         }
        break;
      case 5:
         vard = getindstr (dest);
         strcpy (str[vard].valor, str1);
         break;
   }
}

/*DF-------------------------------------------------------------------------
 * COMPSTR - Comando COMPSTR
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: COMPSTR var , str1, str2
 *                valor de var no retorno
 *                      < 0 - str1 < que str2
 *                      = 0 - str1 = que str2
 *                      > 0 - str1 > que str2
*/
void compstr (void)
{
   int         var;
   int         ok;

   // variavel
   get_token ();

   if (token_type != VARIABLE || *token == '@' || *token == '$')
   {
      printf ("Internal numerical variable expected");
      caifora(1);
   }

   var = get_ind(token);

   // virgula
   get_token();

   if (*token != ',')
   {
      printf ("ERROR. Comma sign expected");
      caifora(1);
   }

   // pega string 1
   ok = ret_string(str1);
   if (!ok)
   {
      printf ("Sintax error in first string (%s)", token);
      caifora (1);
   }

   // virgula
   get_token();

   if (*token != ',')
   {
      printf ("Comma sign expected");
      caifora (3);
   }

   // pega string 2
   ok = ret_string(str2);
   if (!ok)
   {
      printf ("Sintax error in second string (%s)\n", token);
      caifora (3);
   }
   ok = strcmp (str1, str2);
   gate[var].valor = (WVAR) ok;
}

/*DF-------------------------------------------------------------------------
 * EXEC_STRLEN - Comando STRLEN
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: STRLEN var, str
*/
void exec_strlen (void)
{
   int         var;
   int         ok;

   // variavel
   get_token ();

   if (token_type != VARIABLE || *token == '@' || *token == '$')
   {
      printf ("Numerical variable expected");
      caifora(1);
   }

   var = get_ind(token);

   // virgula
   get_token();

   if (*token != ',')
   {
      printf ("ERROR. Comma sign expected");
      caifora(1);
   }

   // pega string 1
   ok = ret_string(str1);
   if (!ok)
   {
      printf ("Invalid string (%s)", token);
      caifora (1);
   }
   ok = strlen (str1);
   gate[var].valor = (WVAR) ok;
}

/*DF-------------------------------------------------------------------------
 * TOUPPER - Comando TOUPPER
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: TOUPPER var. Onde:
 *                               var = nome da variavel interna
 *
 * Converte a string para maiusculo
 *
*/
void exec_toupper (void)
{
   int         var;


   // variavel
   get_token ();

   if (token_type != VARIABLE || *token == '@')
   {
      printf ("TOUPPER: String variable expected");
      caifora(1);
   }

   var = getindstr(token);

   strupr (str[var].valor);
}

/*DF-------------------------------------------------------------------------
 * TOLOWER - Comando TOLOWER
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: TOLOWER var. Onde:
 *                               var = nome da variavel interna
 *
 * Converte a string para minusculo
 *
*/
void exec_tolower (void)
{
   int         var;


   // variavel
   get_token ();

   if (token_type != VARIABLE || *token == '@')
   {
      printf ("TOLOWER: String variable expected");
      caifora(1);
   }

   var = getindstr(token);

   strlwr (str[var].valor);
}

/*DF-------------------------------------------------------------------------
 * EXEC_MID - Comando MID
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: MID $A, $B, INICIO, QTD
 */
void exec_mid (void)
{
   int         var1, ok, tam;
   WVAR        inicio, qtd;

   // variavel 1 que recebera o valor
   get_token ();

   if (!(token_type == VARIABLE && *token == '$'))
   {
      printf ("MID: Internal string expected");
      caifora(1);
   }

   var1 = getindstr (token);

   // virgula
   get_token();
   if (*token != ',')
   {
      printf ("ERROR. Comma sign expected");
      caifora(1);
   }

   ok = ret_string (str1);
   if (!ok)
   {
      printf ("Sintax error in second parameter");
      caifora (1);
   }

   // virgula
   get_token();
   if (*token != ',')
   {
      printf ("ERROR. Comma sign expected");
      caifora(1);
   }

   get_exp (&inicio);

   if (inicio <= 0)
   {
      printf ("ERROR. Parameter should be greater than 0");
      caifora(1);
   }

   // virgula
   get_token();
   if (*token != ',')
   {
      printf ("ERROR. Comma sign expected");
      caifora(1);
   }

   get_exp (&qtd);

   if (qtd <= 0)
   {
      printf ("ERROR. Parameter should be greater than 0");
      caifora(1);
   }

   tam = strlen(str1);
   inicio--;

   // se nao pode extrair
   if (tam < (int) (inicio + qtd))
   {
      str[var1].valor[0] = 0;
      printf ("Could not extract string");
      caifora (3);
      return ;
   }

   memcpy (str[var1].valor, &str1[(int)inicio], (UINT)qtd);
   str[var1].valor[(int)qtd] = 0;
}

/*DF-------------------------------------------------------------------------
 * EXEC_STRCAT - Comando STRCAT
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: STRCAT DEST$, ORIG
 *                              
 *
 * Converte a string para minusculo
 *
*/
void exec_strcat (void)
{
   int         var;

   // variavel
   get_token ();

   if (token_type != VARIABLE || *token != '$')
   {
      printf ("String variable expected");
      caifora(1);
   }

   var = getindstr(token);

   // virgula
   get_token();
   if (*token != ',')
   {
      printf ("ERROR. Comma sign expected");
      caifora(1);
   }

   montastr (str1);
   if (strlen(str1) + strlen(str[var].valor) > 80)
   {
      printf ("Returned string is too big");
      caifora (3);
   }
   strcat (str[var].valor, str1);
}

/*DF-------------------------------------------------------------------------
 * EXECUTAFUNCOES - 
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void ExecutaFuncoes (int funcao, WVAR *result)
{
   double   x;
   struct   tm *newtime;
   time_t   ltime;

   x = (double) *result;

   if (funcao >= DAY && funcao <= SECOND)
   {
      time (&ltime);
      newtime = localtime(&ltime);
      switch (funcao)
      {
         case DAY:
            x = newtime->tm_mday;
            break;
         case MONTH:
            x = newtime->tm_mon+1;
            break;
         case YEAR:
            x = newtime->tm_year;
			 if (x >= 100)
				x -= 100;
            break;
         case HOUR:
            x = newtime->tm_hour;
            break;
         case MINUTE:
            x = newtime->tm_min;
            break;
         case SECOND:
            x = newtime->tm_sec;
            break;
      }
   }
   else
   {
      switch (funcao)
      {
         case ABS:
            x = fabs (x);
            break;

         case SIN:
            x = sin (x);
            break;

         case COS:
            x = cos (x);
            break;

         case FLOOR:
            x = floor (x);
            break;

         case SQRT:
            x = sqrt (x);
            break;

         case LOG:
            x = log10 (x);
            break;

         case LN:
            x = log (x);
            break;

         case CLOCK:
            x = (double) clock();
            break;
      }
   }
   *result = (WVAR) x;
}

/*DF-------------------------------------------------------------------------
 * EXEC_OPEN - Comando OPEN
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:  OPEN "FILENAME" AS 1
 */
void exec_open (void)
{
   char     nome[128];
   FILE     *fd;
   WVAR     fcbn;
   int      fn, ok;

   ok = ret_string(str1);
   if (!ok)
   {
      printf ("Invalid file name (%s)", str1);
      caifora(1);
   }

   fd = fopen (str1, "a+");

   if (fd == NULL)
   {
      printf ("Error while opening file (%s)", token);
      caifora (1);
   }

   get_token();

   if (token_type != COMMAND || tok != AS)
   {
      printf ("Sintax error. 'AS' expected");
      caifora (1);
   }

   // pega o numero do arquivo 1 a 16
   get_exp (&fcbn);

   if (fcbn < 1 || fcbn > 16)
   {
      printf ("Invalid file number (%d)", (int) fcbn);
      caifora (1);
   }

   fn = (int) (fcbn - 1);

   if (fcb[fn].modo != FNONE)
   {
      printf ("File already open (%d)", fn);
      caifora (1);
   }

   strcpy (fcb[fn].nome, nome);
   fcb[fn].fd = fd;
   fcb[fn].modo = FWRITE;
}

/*DF-------------------------------------------------------------------------
 * EXEC_CLOSE - Comando CLOSE
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:  CLOSE fn
 */
void exec_close (void)
{
   WVAR     fn1;
   int      fn;

   get_exp (&fn1);

   fn = (int)fn1;

   if (fn < 1 || fn > 16)
   {
      printf ("Invalid file number (%d)",fn);
      caifora (1);
   }

   fn--;

   if (fcb[fn].fd != NULL)
   {
      fclose (fcb[fn].fd);
   }
   fcb[fn].nome[0] = 0;
   fcb[fn].fd = NULL;
   fcb[fn].modo = FNONE;
}

/*DF-------------------------------------------------------------------------
 * EXEC_FLUSH - Comando FLUSH
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:  FLUSH fn
 */
void exec_flush (void)
{
   WVAR     fn1;
   int      fn;

   get_exp (&fn1);

   fn = (int)fn1;

   if (fn < 1 || fn > 16)
   {
      printf ("Invalid file number (%d)",fn);
      caifora (1);
   }

   fn--;

   if (fcb[fn].fd != NULL)
   {
      fflush (fcb[fn].fd);
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_RENAME - Comando RENAME
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:  rename str1, str1
 */
void exec_rename (void)
{
   int      ok;

   ok = ret_string (str1);
   if (!ok)
   {
      printf ("Invalid file name");
      caifora(1);
   }
   get_token();
   if (*token != ',')
   {
      printf ("Comma sign (,) expected");
      caifora(1);
   }

   ok = ret_string (str2);
   if (!ok)
   {
      printf ("Invalid file name");
      caifora(1);
   }
   if (rename (str1, str2) != 0)
   {
      printf ("Error while renaming file");
      caifora (3);
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_DELETE - Comando DELETE
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:  DELETE str
 */
void exec_delete (void)
{
   montastr (str1);
   if (remove (str1) != 0)
   {
      printf ("Error while deleting file");
      caifora (3);
   }
}


/*DF-------------------------------------------------------------------------
 * EXEC_MKDIR - Comando MKDIR
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:  MKDIR str
 */
void exec_mkdir (void)
{
   montastr (str1);

   if (_mkdir (str1) != 0)
   {
      printf ("Error while creating directory");
      caifora (3);
   }
}
     
/*DF-------------------------------------------------------------------------
 * EXEC_RMDIR - Comando RMDIR
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:  MKDIR str
 */
void exec_rmdir (void)
{
   montastr (str1);

   if (_rmdir (str1) != 0)
   {
      printf ("Error while renaming directory");
      caifora (3);
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_CHDIR - Comando CHDIR
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:  CHDIR str
 */
void exec_chdir (void)
{
   montastr (str1);

   if (_chdir (str1) != 0)
   {
      printf ("Error while changing directory");
      caifora (3);
   }
}


/*DF-------------------------------------------------------------------------
 * EXEC_WRITE - Comando WRITE
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:     WRITE ARQUIVO [PARAM] - param = cmd print
 */
void exec_write (void)
{
   WVAR      answer;
   int      fn;
   FILE     *fd;

   // pega qual arquivo
   get_exp (&answer);

   fn = (int)answer;

   if (fn < 1 || fn > 16)
   {
      printf ("Invalid file number (%d)",fn);
      caifora (1);
   }
   fn--;

   if (!(fcb[fn].modo == FWRITE || fcb[fn].modo == FRW))
   {
      printf ("File (%d) not open for write",fn+1);
      caifora (1);
   }

   // pega a virgula
   get_token();

   if (!(token_type == DELIMITER && *token == ','))
   {
      printf ("Sintax error. Comma sign expected");
      caifora (1);
   }

   fd = fcb[fn].fd;

   montastr (str1);
   fprintf (fd, "%s", str1);
   fflush (fd);
}

/*DF-------------------------------------------------------------------------
 * EXEC_READ - Comando READ
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: READ 1, VAR
 */
void exec_read (void)
{
   int      fn;
   FILE     *fd;
   int      var;
   WVAR     i, answer;
   USHORT   rc;

   // pega qual arquivo
   get_exp (&answer);

   fn = (int)answer;

   if (fn < 1 || fn > 16)
   {
      printf ("Invalid file number (%d)",fn);
      caifora (1);
   }
   fn--;

   if (fcb[fn].modo == FNONE)
   {
      printf ("File (%d) not open", fn+1);
      caifora (1);
   }

   // pega a virgula
   get_token();

   if (*token != ',')
   {
      printf ("Sintax error.");
      caifora (1);
   }

   fd = fcb[fn].fd;

   // nome da variavel
   get_token();

   // se a variavel for string
   if (*token == '$')
   {
      var = getindstr(token);

      fscanf(fd, "%s", str1);

      strcpy (str[var].valor, str1);
   }
   else
   {
      var = get_ind(token);

      // variavel numerica
      fscanf(fd, "%f", &i);

      gate[var].valor = i;

      // se for um gate
      if (gate[var].tipo == GATE)
      {
         rc = Wiz5PutGateVal (hook, gate[var].id, WPGV_WRITE_NOW,
                              (WIZ_GT_VAL) gate[var].valor, 0, 0);
         if (rc != WIZ_NO_ERR)
         {
            printf ("Error %d in PutGateVal, gate is (%s)\n",
                     rc, gate[var].nome);
            caifora (3);
         }
      }
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_SHELL - Comando SHELL
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: SHELL "DIR"
 */
void exec_shell (void)
{
   montastr(str1);

   system (str1);
}

/*DF-------------------------------------------------------------------------
 * EXEC_VPTITLE - Comando VPTITLE
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: VPTITLE tipo, "VP NAME", "NEW TITLE"
 */
void exec_vptitle (void)
{
   WIZ_VP_ID      vpid;
   USHORT         rc;
   WVAR           tipo;
   char           nome[128];
   char           titulo[128];

   // 0 = img, 1 = chr, 2 = ann, 3 = anl
   // tipo do VP
   get_exp (&tipo);

   switch ((int) tipo)
   {
      case 0:
         tipo = VP_IMG;
         break;
      case 1:
         tipo = VP_CHR;
         break;
      case 2:
         tipo = VP_ANN;
         break;
      case 3:
         tipo = VP_ANL;
         break;
      default:
         printf ("Invalid VP type");
         caifora (1);
         return ;
   }
   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // pega o nome do rapaz
   ret_string(nome);

   strupr (nome);

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // pega o novo titulo
   ret_string(titulo);

   rc = Wiz5GetVpId (hook, (USHORT)tipo, nome, &vpid);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in GetVpId", rc);
      caifora (3);
      find_eol();
   }

   rc = Wiz5SetVpTitle (hook, vpid, titulo);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in SetVpTitle", rc);
      caifora (3);
      return ;
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_VPSHOW - Comando VPSHOW
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: VPSHOW tipo "VP NAME"
 */
void exec_vpshow (void)
{
   WIZ_VP_ID      vpid;
   USHORT         rc;
   WVAR           tipo;
   char           nome[128];

   // 0 = img, 1 = chr, 2 = ann, 3 = anl
   // tipo do VP
   get_exp (&tipo);

   switch ((int) tipo)
   {
      case 0:
         tipo = VP_IMG;
         break;
      case 1:
         tipo = VP_CHR;
         break;
      case 2:
         tipo = VP_ANN;
         break;
      case 3:
         tipo = VP_ANL;
         break;
      default:
         printf ("Invalid VP type");
         caifora (1);
   }

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // pega o nome do rapaz
   ret_string (nome);
   strupr (nome);

   rc = Wiz5GetVpId (hook, (USHORT)tipo, nome, &vpid);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in GetVpId", rc);
      caifora (3);
      find_eol();
      return ;
   }

   rc = Wiz5SetVpPosSize (hook, vpid, 0, 0, 0, 0, SVP_SHOW);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in SetVpPosSize", rc);
      caifora (3);
      find_eol();
      return ;
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_VPHIDE - Comando VPHIDE
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: VPHIDE tipo "VP NAME"
 */
void exec_vphide (void)
{
   WIZ_VP_ID      vpid;
   USHORT         rc;
   WVAR           tipo;
   char           nome[128];

   // 0 = img, 1 = chr, 2 = ann, 3 = anl
   // tipo do VP
   get_exp (&tipo);

   switch ((int) tipo)
   {
      case 0:
         tipo = VP_IMG;
         break;
      case 1:
         tipo = VP_CHR;
         break;
      case 2:
         tipo = VP_ANN;
         break;
      case 3:
         tipo = VP_ANL;
         break;
      default:
         printf ("Invalid VP type");
         caifora (3);
         find_eol();
         return ;
   }

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // pega o nome do rapaz
   ret_string (nome);
   strupr (nome);

   rc = Wiz5GetVpId (hook, (USHORT)tipo, nome, &vpid);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in GetVpId", rc);
      caifora (3);
      find_eol();
      return ;
   }

   rc = Wiz5SetVpPosSize (hook, vpid, 0, 0, 0, 0, SVP_HIDE);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in SetVpPosSize", rc);
      caifora (3);
      find_eol();
      return ;
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_VPMIN - Comando VPMIN
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: VPMIN tipo "VP NAME"
 */
void exec_vpmin (void)
{
   WIZ_VP_ID      vpid;
   USHORT         rc;
   WVAR           tipo;
   char           nome[128];

   // 0 = img, 1 = chr, 2 = ann, 3 = anl
   // tipo do VP
   get_exp (&tipo);

   switch ((int) tipo)
   {
      case 0:
         tipo = VP_IMG;
         break;
      case 1:
         tipo = VP_CHR;
         break;
      case 2:
         tipo = VP_ANN;
         break;
      case 3:
         tipo = VP_ANL;
         break;
      default:
         printf ("Invalid VP type");
         caifora (1);
   }

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // pega o nome do rapaz
   ret_string (nome);
   strupr (nome);

   rc = Wiz5GetVpId (hook, (USHORT)tipo, nome, &vpid);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in GetVpId VP = (%s), type %d",
         rc, token, tipo);
      caifora (3);
      find_eol();
      return ;
   }

   rc = Wiz5SetVpPosSize (hook, vpid, 0, 0, 0, 0, SVP_MINIMIZE);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in SetVpPosSize. VP (%s)", rc, nome);
      caifora (3);
      find_eol();
      return ;
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_VPMAX - Comando VPMAX
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: VPMAX tipo "VP NAME"
 */
void exec_vpmax (void)
{
   WIZ_VP_ID      vpid;
   USHORT         rc;
   WVAR           tipo;
   char           nome[128];

   // 0 = img, 1 = chr, 2 = ann, 3 = anl
   // tipo do VP
   get_exp (&tipo);

   switch ((int) tipo)
   {
      case 0:
         tipo = VP_IMG;
         break;
      case 1:
         tipo = VP_CHR;
         break;
      case 2:
         tipo = VP_ANN;
         break;
      case 3:
         tipo = VP_ANL;
         break;
      default:
         printf ("Invalid VP type");
         caifora (1);
   }

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // pega o nome do rapaz
   ret_string (nome);
   strupr (nome);

   rc = Wiz5GetVpId (hook, (USHORT)tipo, nome, &vpid);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in GetVpId", rc);
      caifora (1);
   }

   rc = Wiz5SetVpPosSize (hook, vpid, 0, 0, 0, 0, SVP_MAXIMIZE);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in SetVpPosSize", rc);
      caifora (3);
      find_eol();
      return ;
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_VPRESTORE - Comando VPRESTORE
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: VPRESTORE tipo "VP NAME"
 */
void exec_vprestore (void)
{
   WIZ_VP_ID      vpid;
   USHORT         rc;
   WVAR           tipo;
   char           nome[128];

   // 0 = img, 1 = chr, 2 = ann, 3 = anl
   // tipo do VP
   get_exp (&tipo);

   switch ((int) tipo)
   {
      case 0:
         tipo = VP_IMG;
         break;
      case 1:
         tipo = VP_CHR;
         break;
      case 2:
         tipo = VP_ANN;
         break;
      case 3:
         tipo = VP_ANL;
         break;
      default:
         printf ("Invalid VP type");
         caifora (1);
   }

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // pega o nome do rapaz
   ret_string (nome);
   strupr (nome);

   rc = Wiz5GetVpId (hook, (USHORT)tipo, nome, &vpid);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in GetVpId", rc);
      caifora (3);
      find_eol();
      return ;
   }

   rc = Wiz5SetVpPosSize (hook, vpid, 0, 0, 0, 0, SVP_RESTORE);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in SetVpPosSize", rc);
      caifora (3);
      find_eol();
      return ;
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_VPSWITCH - Comando VPSWITCH
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: VPSWITCH tipo "VP NAME"
 */
void exec_vpswitch (void)
{
   WIZ_VP_ID      vpid;
   USHORT         rc;
   WVAR           tipo;
   char           nome[128];

   // 0 = img, 1 = chr, 2 = ann, 3 = anl
   // tipo do VP
   get_exp (&tipo);

   switch ((int) tipo)
   {
      case 0:
         tipo = VP_IMG;
         break;
      case 1:
         tipo = VP_CHR;
         break;
      case 2:
         tipo = VP_ANN;
         break;
      case 3:
         tipo = VP_ANL;
         break;
      default:
         printf ("Invalid VP type");
         caifora (1);
   }

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // pega o nome do rapaz
   ret_string (nome);
   strupr (nome);

   rc = Wiz5GetVpId (hook, (USHORT)tipo, nome, &vpid);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in GetVpId", rc);
      caifora (3);
      find_eol();
      return ;
   }

   rc = Wiz5SwitchToVp (hook, vpid);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in SwitchToVp", rc);
      caifora (3);
      find_eol();
      return ;
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_VPOPEN - Comando VPOPEN
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: VPOPEN tipo "VP NAME"
 */
void exec_vpopen (void)
{
   WIZ_VP_ID      vpid;
   USHORT         rc;
   WVAR           tipo;
   char           nome[128];

   // 0 = img, 1 = chr, 2 = ann, 3 = anl
   // tipo do VP
   get_exp (&tipo);

   switch ((int) tipo)
   {
      case 0:
         tipo = VP_IMG;
         break;
      case 1:
         tipo = VP_CHR;
         break;
      case 2:
         tipo = VP_ANN;
         break;
      case 3:
         tipo = VP_ANL;
         break;
      default:
         printf ("Invalid VP type");
         caifora (1);
   }

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // pega o nome do rapaz
   ret_string (nome);
   strupr (nome);

   rc = Wiz5LoadVp (hook, (USHORT)tipo, nome, WIZ2_SYNC, &vpid);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in LoadVp", rc);
      caifora (3);
      find_eol();
      return ;
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_VPCLOSE - Comando VPCLOSE
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: VPCLOSE tipo "VP NAME"
 */
void exec_vpclose (void)
{
   WIZ_VP_ID      vpid;
   USHORT         rc;
   WVAR           tipo;
   char           nome[128];

   // 0 = img, 1 = chr, 2 = ann, 3 = anl
   // tipo do VP
   get_exp (&tipo);

   switch ((int) tipo)
   {
      case 0:
         tipo = VP_IMG;
         break;
      case 1:
         tipo = VP_CHR;
         break;
      case 2:
         tipo = VP_ANN;
         break;
      case 3:
         tipo = VP_ANL;
         break;
      default:
         printf ("Invalid VP type");
         caifora (1);
   }

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // pega o nome do rapaz
   ret_string (nome);
   strupr (nome);

   rc = Wiz5GetVpId (hook, (USHORT)tipo, nome, &vpid);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in GetVpId", rc);
      caifora (3);
      find_eol();
      return ;
   }

   rc = Wiz5CloseVp (hook, vpid);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in CloseVp", rc);
      caifora (3);
      find_eol();
      return ;
   }
}


/*DF-------------------------------------------------------------------------
 * EXEC_VPSIZE - Comando VPSIZE
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: VPSIZE tipo, "VP NAME", CX, CY
 */
void exec_vpsize (void)
{
   WIZ_VP_ID      vpid;
   USHORT         rc;
   WVAR           tipo, cx, cy;
   char           nome[128];

   // 0 = img, 1 = chr, 2 = ann, 3 = anl
   // tipo do VP
   get_exp (&tipo);

   switch ((int) tipo)
   {
      case 0:
         tipo = VP_IMG;
         break;
      case 1:
         tipo = VP_CHR;
         break;
      case 2:
         tipo = VP_ANN;
         break;
      case 3:
         tipo = VP_ANL;
         break;
      default:
         printf ("Invalid VP type");
         caifora (1);
         return ;
   }
   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // pega o nome do rapaz
   ret_string (nome);
   strupr (nome);

   rc = Wiz5GetVpId (hook, (USHORT)tipo, nome, &vpid);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in GetVpId", rc);
      caifora (3);
      find_eol();
   }

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // CX
   get_exp (&cx);

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // CY
   get_exp (&cy);

   rc = Wiz5SetVpPosSize (hook, vpid, 0, 0, (short)cx, (short)cy, SVP_SIZE);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in SetVpPosSize", rc);
      caifora (3);
      return ;
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_VPMOVE - Comando VPMOVE
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: VPMOVE tipo, "VP NAME", X, Y
 */
void exec_vpmove (void)
{
   WIZ_VP_ID      vpid;
   USHORT         rc;
   WVAR           tipo, x, y;
   char           nome[128];

   // 0 = img, 1 = chr, 2 = ann, 3 = anl
   // tipo do VP
   get_exp (&tipo);

   switch ((int) tipo)
   {
      case 0:
         tipo = VP_IMG;
         break;
      case 1:
         tipo = VP_CHR;
         break;
      case 2:
         tipo = VP_ANN;
         break;
      case 3:
         tipo = VP_ANL;
         break;
      default:
         printf ("Invalid VP type");
         caifora (1);
         return ;
   }
   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // pega o nome do rapaz
   ret_string (nome);
   strupr (nome);

   rc = Wiz5GetVpId (hook, (USHORT)tipo, nome, &vpid);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in GetVpId", rc);
      caifora (3);
      find_eol();
   }

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // X
   get_exp (&x);

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // Y
   get_exp (&y);

   rc = Wiz5SetVpPosSize (hook, vpid, (short)x, (short)y, 0, 0, SVP_MOVE);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in SetVpPosSize", rc);
      caifora (3);
      return ;
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_VPSIZEMOVE - Comando VPSIZEMOVE
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: VPSIZEMOVE tipo, "VP NAME", CX, CY, X, Y
 */
void exec_vpsizemove (void)
{
   WIZ_VP_ID      vpid;
   USHORT         rc;
   WVAR           tipo, cx, cy, x, y;
   char           nome[128];

   // 0 = img, 1 = chr, 2 = ann, 3 = anl
   // tipo do VP
   get_exp (&tipo);

   switch ((int) tipo)
   {
      case 0:
         tipo = VP_IMG;
         break;
      case 1:
         tipo = VP_CHR;
         break;
      case 2:
         tipo = VP_ANN;
         break;
      case 3:
         tipo = VP_ANL;
         break;
      default:
         printf ("Invalid VP type");
         caifora (1);
         return ;
   }
   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // pega o nome do rapaz
   ret_string (nome);
   strupr (nome);

   rc = Wiz5GetVpId (hook, (USHORT)tipo, nome, &vpid);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in GetVpId", rc);
      caifora (3);
      find_eol();
   }

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // X
   get_exp (&x);

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // Y
   get_exp (&y);

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // CX
   get_exp (&cx);

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // CY
   get_exp (&cy);

   rc = Wiz5SetVpPosSize (hook, vpid,
                  (short)x, (short)y, (short)cx, (short)cy, SVP_SIZEMOVE);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in SetVpPosSize", rc);
      caifora (3);
      return ;
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_VPQUERY - Comando VPQUERY
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: VPQUERY tipo, "VP NAME", CX, CY, X, Y
 */
void exec_vpquery (void)
{
   WIZ_VP_ID      vpid;
   WIZ_VP         vp;
   USHORT         rc;
   WVAR           tipo;
   int            cx, cy, x, y;
   char           nome[128];

   // 0 = img, 1 = chr, 2 = ann, 3 = anl
   // tipo do VP
   get_exp (&tipo);

   switch ((int) tipo)
   {
      case 0:
         tipo = VP_IMG;
         break;
      case 1:
         tipo = VP_CHR;
         break;
      case 2:
         tipo = VP_ANN;
         break;
      case 3:
         tipo = VP_ANL;
         break;
      default:
         printf ("Invalid VP type");
         caifora (1);
         return ;
   }
   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // pega o nome do rapaz
   ret_string (nome);
   strupr (nome);

   rc = Wiz5GetVpId (hook, (USHORT)tipo, nome, &vpid);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in GetVpId", rc);
      caifora (3);
      find_eol();
   }

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // pega o id das variaveis internas

   /////////////// CX
   get_token();

   if (token_type != VARIABLE || *token == '@' || *token == '$')
   {
      printf ("Sintax error. Missing or invalid variable type");
      caifora (3);
   }
   cx = get_ind (token);

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   /////////////// CY
   get_token();

   if (token_type != VARIABLE || *token == '@' || *token == '$')
   {
      printf ("Sintax error. Missing or invalid variable type");
      caifora (3);
   }
   cy = get_ind (token);

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   /////////////// X
   get_token();

   if (token_type != VARIABLE || *token == '@' || *token == '$')
   {
      printf ("Sintax error. Missing or invalid variable type");
      caifora (3);
   }
   x = get_ind (token);

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   /////////////// Y
   get_token();

   if (token_type != VARIABLE || *token == '@' || *token == '$')
   {
      printf ("Sintax error. Missing or invalid variable type");
      caifora (3);
   }
   y = get_ind (token);

   rc = Wiz5QueryVp (hook, vpid, &vp);

   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in Wiz5QueryVp");
      caifora(3);
      find_eol();
      return ;
   }
   gate[cx].valor = (WVAR) vp.cx;
   gate[cy].valor = (WVAR) vp.cy;
   gate[ x].valor = (WVAR) vp.x;
   gate[ y].valor = (WVAR) vp.y;
}


/*DF-------------------------------------------------------------------------
 * EXEC_RLOAD - Comando RLOAD
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: RLOAD "RCP FILE NAME"
 */
void exec_rload (void)
{
   USHORT   rc;

   // nome da receita
   montastr (str1);

   strupr (str1);

   rc = Wiz5LoadRecipe (hook, str1);

   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d while loading recipe (%s)", rc, str1);
      caifora (3);
      find_eol();
   }
}


/*DF-------------------------------------------------------------------------
 * EXEC_RSAVE - Comando RSAVE
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void exec_rsave (void)
{
   USHORT   rc;

   // nome da receita
   montastr (str1);

   strupr (str1);

   rc = Wiz5SaveRecipe (hook, str1, "SCRIPT recipe");

   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d while saving recipe (%s)", rc, str1);
      caifora (3);
      find_eol();
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_GETUSERNAME - Comando GETUSERNAME
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void exec_getusername (void)
{
   USHORT      rc;
   int         var;

   // nome da variavel interna string que vai receber o valor
   get_token();

   if (token_type != VARIABLE)
   {
      printf ("Sintax error. Missing variable");
      caifora (1);
      find_eol();
      return ;
   }

   if (*token != '$')
   {
      printf ("Sintax error. Variable must be internal string");
      caifora (1);
      find_eol();
      return ;
   }

   var = getindstr (token);

   rc = Wiz5GetUserName (hook, str1);

   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in GetUserName", rc);
      caifora (1);
      find_eol();
      return ;
   }

   strcpy (str[var].valor, str1);
}

/*DF-------------------------------------------------------------------------
 * EXEC_ZONE - Comando GOTOZONE
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void exec_zone (void)
{
   WIZ_VP_ID      vpid;
   USHORT         rc;
   char            zona[128];

   // pega o nome do vp
   get_token();

   if (token_type != QUOTE)
   {
      printf ("Invalid VP name");
      caifora (1);
      find_eol();
      return ;
   }

   strupr (token);

   rc = Wiz5GetVpId (hook, VP_IMG, token, &vpid);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in GetVpId", rc);
      caifora (3);
      find_eol();
      return ;
   }

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
      find_eol();
      return ;
   }

   // pega o nome da zona
   ret_string (zona);
   strupr (zona);

   rc = Wiz5GotoNamedZone (hook, vpid, zona);

   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in GotoZone\n", rc);
      caifora (3);
      find_eol();
      return ;
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_WAIT - Comando WAIT
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: WAIT time
 */
void exec_wait (void)
{
   get_token();

#ifdef WIN32
   Sleep (atol(token));
#else
   DosSleep (atol(token));
#endif
}

/*DF-------------------------------------------------------------------------
 * RET_STRING - Retorna um string 
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
int ret_string (char *strx)
{
   USHORT      rc;
   WIZ_GT_ID   id;
   int         var;
   ULONG       formato;
   ULONG       seg;
   USHORT      mseg;


   get_token ();

   switch (token_type)
   {
      case QUOTE:
         strcpy (strx, token);
         break;
      case VARIABLE:
         // se for um gate
         if (*token == '@')
         {
            // verifica se e' um gate string
            rc = Wiz5GetGateId (hook, token+1, &id);
            if (rc != WIZ_NO_ERR)
            {
               printf ("Gate not found (%s)\n", token);
               return FALSE;
            }
            rc = Wiz5GetGateFormat (hook, id, &formato);
            if (formato != WIZ_GT_FRMT_STRING)
            if (rc != WIZ_NO_ERR)
            {
               printf ("(%s) is not a string gate\n", token);
               return FALSE;
            }
            rc = Wiz5GetGateStr (hook, WGGV_CURRENT, id, strx, &seg, &mseg);
            if (rc != WIZ_NO_ERR)
            {
               printf ("Error %d in GetGateStr\n", rc);
               return FALSE;
            }
         }
         else
         {
            // string interna
            if (*token == '$')
            {
               var = getindstr (token);
               strcpy (strx, str[var].valor);
            }
            else 
            {
               printf ("Invalid String\n");
               return FALSE;
            }
         }
         break;
      default:
         printf ("Invalid variable or string (%s)\n", token);
         find_eol();
         return FALSE;
   }
   return TRUE;
}

/*DF-------------------------------------------------------------------------
 * EXEC_GETSERNUM - Comando GETSERNUM
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: GETSERNUM VAR
 */
void exec_getsernum (void)
{
   USHORT      rc;
   int         var;
   USHORT      ser;
   USHORT      agent;

   // nome da variavel interna que vai receber o valor
   get_token();

   if (token_type != VARIABLE)
   {
      printf ("Sintax error. Missing variable");
      caifora (1);
      find_eol();
      return ;
   }

   if (*token == '$' || *token == '@')
   {
      printf ("Sintax error. Variable must be internal");
      caifora (1);
      find_eol();
      return ;
   }

   var = get_ind (token);

   rc = Wiz5GetPlugSerNum (hook, &agent, &ser);

   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in GetPlugSerNum", rc);
      caifora (1);
      find_eol();
      return ;
   }
   gate[var].valor = (WVAR) ser;
}


/*DF-------------------------------------------------------------------------
 * GERAPWD - 
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
int GeraPWD (void)
{
   USHORT      ser;
   USHORT      agent;
   LONG        pw;        
   float       a,b;
   USHORT      rc;

   rc = Wiz5GetPlugSerNum (hook, &agent, &ser);
   if (rc)
   {
      fprintf (stdout, "FATAL ERROR %d in GetPlugSerNum\n",rc);
      return TRUE;
   }
   a = (float)ser;
   b = (float)fabs((cos ((a * 140000684) + 14001)) * 10000000);

   pw = (ULONG) b + 5;

   if (pw == atol(senhadigitada))
      return FALSE;
	err (ERR_RECORD, "WizScript read key number %u",ser);
   return TRUE;
}

/*DF-------------------------------------------------------------------------
 * EXEC_STARTALERT - Comando STARTALERT
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: STARTALERT TEXT
 */
void exec_startalert (void)
{
   USHORT         rc;
   WIZ_ALERT_ID   alert;
   WIZ_ALERT_ATT  att;
   char           texto[256];
   ULONG          classe;
   int            a;

   // pega o texto do alarme
   montastr (texto);

   // monta a classe + target
   switch ((int)gate[_target].valor)
   {
      case 1:
         classe = ALERT_PRINTER;
         break;
      case 2:
         classe = ALERT_ANNUNCIATOR;
         break;
      case 3:
         classe = ALERT_PRINTER | ALERT_ANNUNCIATOR;
         break;
      case 4:
         classe = ALERT_POP_UP;
         break;
      case 5:
         classe = ALERT_PRINTER | ALERT_POP_UP;
         break;
      case 6:
         classe = ALERT_ANNUNCIATOR | ALERT_POP_UP;
         break;
      case 7:
         classe = ALERT_PRINTER | ALERT_ANNUNCIATOR | ALERT_POP_UP;
         break;
      default:
         classe = ALERT_ANNUNCIATOR;
         break;
   }

   // classe do usuario
   classe |= (int)gate[_userclass].valor & 0xffff;

   memset (&att, 0, sizeof(WIZ_ALERT_ATT));
   a = (int)gate[_atrib].valor & 0x77;

   att.Discard  |= (a &  1) ? 1 : 0;
   att.AutoAck  |= (a &  2) ? 1 : 0;
   att.AutoTerm |= (a &  4) ? 1 : 0;
   att.History  |= (a & 16) ? 1 : 0;
   att.System   |= (a & 32) ? 1 : 0;
   att.AckClass |= (a & 64) ? 1 : 0;

   rc = Wiz5StartAlert (hook, str[_familia].valor,
                              texto,
                              (USHORT) gate[_severidade].valor,
                              classe,
                              (USHORT) gate[_zona].valor,
                              NULL,                         // info file
                              att,
                              0L,0,
                              ALARM_EVENT,
                              (USHORT)-1,
                              &alert);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in Wiz5StartAlert", rc);
      caifora(1);
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_STAMPALERT - Comando STAMPALERT
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: STARTALERT ALERTID, [ACK|END]
 */
void exec_stampalert (void)
{
   USHORT         rc;
   WIZ_ALERT_ID   alert;
   WVAR            estado;
   WVAR            alertid;
   WIZ_ALERT        alminfo;


   get_exp (&alertid);
   alert = (WIZ_ALERT_ID) alertid;

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   get_exp (&estado);

   // pega informacao do estado do alarme, pois o mesmo
   // pode ja nao existir
   rc = Wiz5GetAlert (hook, alert, &alminfo);
   if (rc != WIZ_NO_ERR)
   {
      fprintf (stdout, 
         "WARNING!. Alert %d does not exist anymore. Error %d in StampAlert",
               alert, rc);
      caifora(3);
      return;
   }

   // verifica se ja esta reconhecido ou terminado
   // o ze quer reconhecer
   if (estado == 0.0)
   {
      if (alminfo.Ack.SecondsSince1970 != 0)
      {
         // a porra ja foi reconhecida por alguem
         fprintf (stdout, "WARNING!. Alert already acknowledge by someone else");
         caifora(3);
         return;
      }
   }
   else
   {
      if (alminfo.End.SecondsSince1970 != 0)
      {
         // a porra ja foi terminado por alguem
         fprintf (stdout, "WARNING!. Alert already ended by someone else");
         caifora(3);
         return;
      }
   }

   rc = Wiz5StampAlert (hook, 1L, &alert,
      (USHORT)((estado == 0.0) ? WIZ_ACK_ALERT : WIZ_END_ALERT),
      0L, 0, "");

   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in Wiz5StampAlert", rc);
      caifora(1);
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_SETALERTTEXT - Comando SETALERTTEXT
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *                           0   <> 0
 * descricao: STARTALERT ALERTID, [ACK|END]
 */
void exec_setalerttext (void)
{
   USHORT         rc;
   WVAR           alertid;
   int           ok;      

   get_exp (&alertid);

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // pega o novo texto
   ok = ret_string  (str1);
   if (!ok)
   {
      printf ("Invalid alert text (%s)",str1);
      caifora(1);
   }

   rc = Wiz5SetAlertText (hook, (WIZ_ALERT_ID)alertid, str1);

   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in Wiz5SetAlertText", rc);
      caifora(1);
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_EXIST - Comando EXIST
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *                           
 * descricao: EXIST VAR , FILENAME
 */
void exec_exist (void)
{
   FILE      *fd;      
   int      var;
   int      ok;

   // pega o nome da variavel
   get_token ();

   if (token_type != VARIABLE || *token == '@' || *token == '$')
   {
      printf ("Internal numerical variable expected");
      caifora(1);
   }

   var = get_ind(token);

   // virgula
   get_token();

   if (*token != ',')
   {
      printf ("Sintax error. Comma sign expected");
      caifora(1);
   }

   // pega string 1
   ok = ret_string(str1);
   if (!ok)
   {
      printf ("Sintax error. Invalid string (%s)", token);
      caifora (1);
   }

   fd = fopen (str1, "r");

   if (fd == NULL)
   {
      gate[var].valor = 0;
   }
   else
   {
      gate[var].valor = 1;
      fclose(fd);
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_SHOWLAYER - Comando SHOWLAYER
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void exec_showlayer (void)
{
   WIZ_VP_ID      vpid;
   USHORT         rc;
   int            ok;
   LAYER_STAT     layer;

   // pega o nome do VP
   ok = ret_string  (str1);
   if (!ok)
   {
      printf ("Invalid ViewPort name (%s)",str1);
      caifora(1);
   }
   strupr (str1);
   
   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // pega o nome do layer
   ok = ret_string  (str2);
   if (!ok)
   {
      printf ("Invalid layer name (%s)",str2);
      caifora(1);
   }
   strupr (str2);

   rc = Wiz5GetVpId (hook, VP_IMG, str1, &vpid);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in GetVpId", rc);
      caifora (3);
      find_eol();
      return ;
   }
   layer.Att = LAYER_SHOW;
   strcpy (layer.Name, str2);

   rc = Wiz5SetLayersStatus (hook, vpid, 1, &layer);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in SetLayerStatus", rc);
      caifora(3);
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_SHOWLAYER - Comando SHOWLAYER
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void exec_layerstatus (void)
{
   WIZ_VP_ID      vpid;
   USHORT         rc;
   int            ok;
   LAYER_STAT     layer[6];
   USHORT         nl,nl2;
   WVAR            nlx;

   // pega o nome do VP
   ok = ret_string  (str1);
   if (!ok)
   {
      printf ("Invalid ViewPort name (%s)",str1);
      caifora(1);
   }
   strupr (str1);
   
   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // numero de layers
   get_exp(&nlx);
   nl = (USHORT) nlx;

   if (nl < 1 || nl > 6)
   {
      printf ("Invalid numbers of layers");
      caifora(1);
   }

   rc = Wiz5GetVpId (hook, VP_IMG, str1, &vpid);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in GetVpId", rc);
      caifora (3);
      find_eol();
      return ;
   }

   for (nl2 = 0; nl2 < nl; nl2++)
   {
      // VIRGULA
      get_token();
      if (*token != ',')
      {
         printf ("Sintax error. Token ',' expected");
         caifora (1);
      }

      // pega o nome do layer
      ok = ret_string  (str2);
      if (!ok)
      {
         printf ("Invalid layer name (%s)",str2);
         caifora(1);
      }
      strupr (str2);

      strcpy (layer[nl2].Name, str2);

      // VIRGULA
      get_token();
      if (*token != ',')
      {
         printf ("Sintax error. Token ',' expected");
         caifora (1);
      }

      get_exp(&nlx);

      switch ((int)nlx)
      {
         case 0:
            layer[nl2].Att = LAYER_SHOW;
            break;
         case 1:
            layer[nl2].Att = LAYER_HIDE;
            break;
         default:
            layer[nl2].Att = LAYER_DEFAULT;
            break;
      }
   }

   rc = Wiz5SetLayersStatus (hook, vpid, nl, layer);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in SetLayerStatus", rc);
      caifora(3);
   }
}


/*DF-------------------------------------------------------------------------
 * EXEC_HIDELAYER - Comando HIDELAYER
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void exec_hidelayer (void)
{
   WIZ_VP_ID      vpid;
   USHORT         rc;
   int            ok;
   LAYER_STAT     layer;

   // pega o nome do VP
   ok = ret_string  (str1);
   if (!ok)
   {
      printf ("Invalid ViewPort name (%s)",str1);
      caifora(1);
   }
   strupr (str1);
   
   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // pega o nome do layer
   ok = ret_string  (str2);
   if (!ok)
   {
      printf ("Invalid layer name (%s)",str2);
      caifora(1);
   }
   strupr (str2);

   rc = Wiz5GetVpId (hook, VP_IMG, str1, &vpid);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in GetVpId", rc);
      caifora (3);
      find_eol();
      return ;
   }
   layer.Att = LAYER_HIDE;
   strcpy (layer.Name, str2);

   rc = Wiz5SetLayersStatus (hook, vpid, 1, &layer);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in SetLayerStatus", rc);
      caifora(3);
   }
}


/*DF-------------------------------------------------------------------------
 * EXEC_RESTORELAYER - Comando RESTORELAYER
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void exec_restorelayer (void)
{
   WIZ_VP_ID      vpid;
   USHORT         rc;
   int            ok;
   LAYER_STAT     layer;

   // pega o nome do VP
   ok = ret_string  (str1);
   if (!ok)
   {
      printf ("Invalid ViewPort name (%s)",str1);
      caifora(1);
   }
   strupr (str1);
   
   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   // pega o nome do layer
   ok = ret_string  (str2);
   if (!ok)
   {
      printf ("Invalid layer name (%s)",str2);
      caifora(1);
   }
   strupr (str2);

   rc = Wiz5GetVpId (hook, VP_IMG, str1, &vpid);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in GetVpId", rc);
      caifora (3);
      find_eol();
      return ;
   }
   layer.Att = LAYER_DEFAULT;
   strcpy (layer.Name, str2);

   rc = Wiz5SetLayersStatus (hook, vpid, 1, &layer);
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d in SetLayerStatus", rc);
      caifora(3);
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_INDIRECT - Comando INDIRECT
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: INDIRECT GATE, GATE
 */
void exec_indirect (void)
{
   int         v1, v2;
   int         j;
   WIZ_GT_ID   g1, g2;

   token_type = get_token();
   if (token_type != VARIABLE && *token != '@')
   {
      printf ("Numerical gate expected");
      caifora(1);
   }
   v1 = get_ind (token);
   g1 = gate[v1].id;

   // VIRGULA
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Token ',' expected");
      caifora (1);
   }

   g2 = 0;

   token_type = get_token();
   if (token_type != VARIABLE && *token != '@')
   {
      // o segundo parametro pode ser NONE, para desligar
      if (token_type == COMMAND && tok == NONE)
         g2 = 99999;
      else
      {
         printf ("Numerical gate expected");
         caifora(1);
      }
   }
   if (g2 != 99999)
   {
      v2 = get_ind (token);
      g2 = gate[v2].id;
   }

   if (g1 == g2)
   {
      printf ("Invalid gates");
      caifora(1);
   }

   // procura se g1 ja esta' na lista
   for (j = 0; j < NUMINDIRECT; j++)
   {
      if (tabind[j].g1 == g1)
      {
         // substitui o segundo gate
         tabind[j].g2 = g2;
         if (g2 == 99999)
            tabind[j].g1 = g2;
         return ;
      }
   }

   if (g2 == 99999)
      return ;

   // se nao existe, cria uma entrada
   for (j = 0; j < NUMINDIRECT; j++)
   {
      if (tabind[j].g1 == 99999)
      {
         tabind[j].g1 = g1;
         tabind[j].g2 = g2;
         return ;
      }
   }
   // se chegar ate aqui, tabela cheia
   printf ("Indirect table is full");
   caifora(1);
}

/*DF-------------------------------------------------------------------------
 * EXEC_STR - Comando STR
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: STR STR1, BASE (10, 16, 8), EXP
 */
void exec_str (void)
{
   int      var;
   WVAR     valor;
   WVAR     base;

   get_token();
   
   if (*token != '$' || token_type != VARIABLE)
   {
      printf ("Invalid string variable");
      caifora (1);
   }

   var = getindstr (token);

   get_token();
   if (*token != ',')
   {
      printf ("Sintax error");
      caifora(1);
   }

   get_exp (&base);

   get_token();
   if (*token != ',')
   {
      printf ("Sintax error");
      caifora(1);
   }

   get_exp (&valor);

   switch ((int)base)
   {
      case 8:
         sprintf (str[var].valor, "%o", (int) valor);
         break;
      case 16:
         sprintf (str[var].valor, "%x", (int) valor);
         break;
      default:
         sprintf (str[var].valor, "%d", (int) valor);
         break;
   }
}

/*DF-------------------------------------------------------------------------
 * EXEC_VAL - Comando VAL
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: VAL VAR, BASE , STR
 */
void exec_val (void)
{
   int      ok;
   int      var;
   int      valor;
   WVAR     base;

   get_token();
   
   if (token_type != VARIABLE || *token == '$' || *token == '@')
   {
      printf ("Variable expected");
      caifora (1);
   }

   var = get_ind (token);

   get_token();
   if (*token != ',')
   {
      printf ("Sintax error");
      caifora(1);
   }

   get_exp (&base);

   get_token();
   if (*token != ',')
   {
      printf ("Sintax error");
      caifora(1);
   }

   ok = ret_string(str1);
   if (!ok)
   {
      printf ("Invalid string");
      caifora(1);
   }

   switch ((int)base)
   {
      case 8:
         sscanf (str1, "%o", &valor);
         break;
      case 16:
         sscanf (str1, "%x", &valor);
         break;
      default:
         sscanf (str1, "%d", &valor);
         break;
   }
   gate[var].valor = (WVAR) valor;
}

/*DF-------------------------------------------------------------------------
 * EXEC_LOGIN - Comando LOGIN
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: LOGIN USER, PASSWORD
 */
void exec_login (void)
{
   char     user[128], pwd[128];
   int      ok;

   ok = ret_string(user);
   if (!ok)
   {
      printf ("Invalid user name");
      caifora(1);
   }

   get_token();
   if (*token != ',')
   {
      printf ("Sintax error");
      caifora(1);
   }

   ok = ret_string(pwd);
   if (!ok)
   {
      printf ("Invalid password");
      caifora(1);
   }

   Wiz5LoginUser (hook, user, pwd);
}

/*DF-------------------------------------------------------------------------
 * EXEC_VERIFYUSER - Comando VERIFYUSER
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: VERIFYUSER VAR, USER, PASSWORD
 */
void exec_verifyuser (void)
{
   char     user[128], pwd[128];
   int      ok;
   int      var;
   UINT     rc;


   get_token();
   if (token_type != VARIABLE || *token == '$' || *token == '@')
   {
      printf ("Sintax error. Variable expected");
      caifora (3);
   }

   var = get_ind (token);

   get_token();
   if (*token != ',')
   {
      printf ("Sintax error");
      caifora(1);
   }

   ok = ret_string(user);
   if (!ok)
   {
      printf ("Invalid user name");
      caifora(1);
   }

   get_token();
   if (*token != ',')
   {
      printf ("Sintax error");
      caifora(1);
   }

   ok = ret_string(pwd);
   if (!ok)
   {
      printf ("Invalid password");
      caifora(1);
   }

   rc = Wiz5VerifyUser (hook, user, pwd);

   if (rc != WIZ_NO_ERR)
      gate[var].valor = 1;
   else 
      gate[var].valor = 0;
}

/*DF-------------------------------------------------------------------------
 * EXEC_GETBKPMODE - Comando GETBKPMODE
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void exec_getbkpmode (void)
{
   int      var;
   ULONG    mode;

   get_token();
   if (token_type != VARIABLE || *token == '$' || *token == '@')
   {
      printf ("Sintax error. Variable expected");
      caifora (3);
   }

   var = get_ind (token);

   Wiz5GetBackupMode (hook, &mode);

   gate[var].valor = (WVAR) mode;

}

/*DF-------------------------------------------------------------------------
 * EXEC_SETBKPMODE - Comando setBKPMODE
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void exec_setbkpmode (void)
{
   WVAR     mode;
   ULONG    newmode;

   get_exp (&mode);

   if (mode)
      newmode = HBMODE_ACTIVE;
   else 
      newmode = HBMODE_PASSIVE;

   Wiz5SetBackupMode (hook, newmode);
}

/*DF-------------------------------------------------------------------------
 * EXEC_GETNETCFG - Comando Get network configuration
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: GETNETCFG $NAME, ID, ATTRIBUTE, $SERVER, BKPFREQ, STATIONS
 */
void exec_GetNetCfg (void)
{
	int			var;
	WIZ_STN_ID	id;
	ULONG			att,freq;
	ULONG			estacoes;
	USHORT		rc;
	USHORT		NPIIdx;

	rc = Wiz5GetLocalStationCfg (hook, str1, &id, &NPIIdx, &att, str2, &freq);
   if (rc != WIZ_NO_ERR)
   {
      printf ("ERROR (%d). In Wiz5GetLocalStationCfg",rc);
		find_eol();
      caifora (3);
   }

	rc = Wiz5GetNetInfo (hook, &estacoes);
   if (rc != WIZ_NO_ERR)
   {
      printf ("ERROR (%d). In Wiz5GetNetInfo",rc);
		find_eol();
      caifora (3);
   }

	// update local station name
   get_token();
   if (token_type != VARIABLE || *token != '$')
   {
      printf ("Sintax error. Internal string variable expected for the NAME");
      caifora (3);
   }
   var = getindstr (token);
	strcpy (str[var].valor, str1);

   // virgula
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Comma expected");
      caifora(1);
   }

	// update local station id
   get_token();
   if (token_type != VARIABLE || *token == '@' || *token == '$')
   {
      printf ("Sintax error. Internal numerical variable expected for the ID");
      caifora (3);
   }
   var = get_ind (token);
	gate[var].valor = (WVAR) id;

   // virgula
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Comma expected");
      caifora(1);
   }

	// update local station attribute
   get_token();
   if (token_type != VARIABLE || *token == '@' || *token == '$')
   {
      printf ("Sintax error. Internal numerical variable expected for the ATTRIBUTE");
      caifora (3);
   }
   var = get_ind (token);
	gate[var].valor = (WVAR) att;

   // virgula
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Comma expected");
      caifora(1);
   }

	// update server name
   get_token();
   if (token_type != VARIABLE || *token != '$')
   {
      printf ("Sintax error. Internal string variable expected for the SERVERNAME");
      caifora (3);
   }
   var = getindstr (token);
	strcpy (str[var].valor, str2);

   // virgula
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Comma expected");
      caifora(1);
   }

	// update backup station update time
   get_token();
   if (token_type != VARIABLE || *token == '@' || *token == '$')
   {
      printf ("Sintax error. Internal numerical variable expected for the FREQUENCY");
      caifora (3);
   }
   var = get_ind (token);
	gate[var].valor = (WVAR) freq;

   // virgula
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Comma expected");
      caifora(1);
   }

	// update number of stations
   get_token();
   if (token_type != VARIABLE || *token == '@' || *token == '$')
   {
      printf ("Sintax error. Internal numerical variable expected for the STATIONS");
      caifora (3);
   }
   var = get_ind (token);
	gate[var].valor = (WVAR) id;
}

/*DF-------------------------------------------------------------------------
 * EXEC_GETSTATION - Comando Get station configuration
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: GETSTATION INDEX, RC, $NAME, ID, ATTRIBUTE
 */
void exec_GetStation (void)
{
	int			var, erro;
	WIZ_STN_ID	id;
	ULONG			att;
	USHORT		rc;
	WVAR			indice;

	// station index
	get_exp (&indice);

	if (indice == 35)
	{
		indice = 0;
		indice = 35;
	}
	rc = Wiz5GetStationDef (hook, (ULONG)indice, str1, &id, &att);

   // virgula
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Comma expected");
      caifora(1);
   }

	// return code
   get_token();
   if (token_type != VARIABLE || *token == '@' || *token == '$')
   {
      printf ("Sintax error. Internal numerical variable expected for the ERROR");
      caifora (3);
   }
   erro = get_ind (token);
	gate[erro].valor = (WVAR) rc;
	if (rc != WIZ_NO_ERR)
	{
		find_eol();
		return;
	}

   // virgula
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Comma expected");
      caifora(1);
   }

	// update station name
   get_token();
   if (token_type != VARIABLE || *token != '$')
   {
      printf ("Sintax error. Internal string variable expected for the NAME");
      caifora (3);
   }
   var = getindstr (token);
	strcpy (str[var].valor, str1);

   // virgula
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Comma expected");
      caifora(1);
   }

	// update station id
   get_token();
   if (token_type != VARIABLE || *token == '@' || *token == '$')
   {
      printf ("Sintax error. Internal numerical variable expected for the ID");
      caifora (3);
   }
   var = get_ind (token);
	gate[var].valor = (WVAR) id;

   // virgula
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error. Comma expected");
      caifora(1);
   }

	// update local station attribute
   get_token();
   if (token_type != VARIABLE || *token == '@' || *token == '$')
   {
      printf ("Sintax error. Internal numerical variable expected for the ATTRIBUTE");
      caifora (3);
   }
   var = get_ind (token);
	gate[var].valor = (WVAR) att;
}


/*DF-------------------------------------------------------------------------
 * EXEC_SETBIT - Comando SETBIT
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: SETBIT VAR, BIT
 */
void exec_setbit (void)
{
   int   ind;
   WVAR   fbit;
   int   bit, val;
   USHORT   rc;

   get_token();
   if (token_type != VARIABLE || *token == '$')
   {
      printf ("Sintax error. Variable expected");
      caifora (1);
   }

   ind = get_ind(token);
   if (gate[ind].wiztipo == WIZ_GT_FRMT_STRING && gate[ind].tipo == GATE)
   {
      printf ("Sintax error. Must be a numerical variable");
      find_eol();
      caifora (3);
   }

   // virgula
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error");
      caifora(1);
   }

   get_exp(&fbit);
   bit = (int) fbit;

   val = (int)gate[ind].valor;

   val |= 1 << bit;

   // se for gate, escreve
   if (gate[ind].tipo == GATE)
   {
      // se tem limite
      if (gate[ind].min < gate[ind].max)
      {
         val = (int)min ((double)val, gate[ind].max);
         val = (int)max ((double)val, gate[ind].min);
      }
      // atualiza db externa
      rc = Wiz5PutGateVal (hook, gate[ind].id, WPGV_WRITE_NOW,
                           (WIZ_GT_VAL) val, 0, 0);
      if (rc != WIZ_NO_ERR)
      {
         printf ("ERROR (%d). In PutGateVal, gate is (%s)",
                  rc, gate[ind].nome);
         caifora (3);
      }

   }
   // atualiza db interna
   gate[ind].valor = (WVAR) val;
}

/*DF-------------------------------------------------------------------------
 * EXEC_RESETBIT - Comando RESETBIT
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: RESETBIT ind, BIT
 */
void exec_resetbit (void)
{
   int   ind;
   WVAR   fbit;
   int   bit, val;
   USHORT   rc;

   get_token();
   if (token_type != VARIABLE || *token == '$')
   {
      printf ("Sintax error. Variable expected");
      caifora (1);
   }

   ind = get_ind(token);
   if (gate[ind].wiztipo == WIZ_GT_FRMT_STRING && gate[ind].tipo == GATE)
   {
      printf ("Sintax error. Must be a numerical variable");
      find_eol();
      caifora (3);
   }

   // virgula
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error");
      caifora(1);
   }

   get_exp(&fbit);
   bit = (int) fbit;

   val = (int)gate[ind].valor;

   val &= ~(1 << bit);

   // se for gate, escreve
   if (gate[ind].tipo == GATE)
   {
      // se tem limite
      if (gate[ind].min < gate[ind].max)
      {
         val = (int)min ((double)val, gate[ind].max);
         val = (int)max ((double)val, gate[ind].min);
      }
      // atualiza db externa
      rc = Wiz5PutGateVal (hook, gate[ind].id, WPGV_WRITE_NOW,
                           (WIZ_GT_VAL) val, 0, 0);
      if (rc != WIZ_NO_ERR)
      {
         printf ("ERROR (%d). In PutGateVal, gate is (%s)",
                  rc, gate[ind].nome);
         caifora (3);
      }

   }
   // atualiza db interna
   gate[ind].valor = (WVAR) val;
}

/*DF-------------------------------------------------------------------------
 * EXEC_TOGGLEBIT - Comando TOGGLE
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: TOGGLEBIT ind, BIT
 */
void exec_togglebit (void)
{
   int   ind;
   WVAR   fbit;
   int   bit, val;
   USHORT   rc;

   get_token();
   if (token_type != VARIABLE || *token == '$')
   {
      printf ("Sintax error. Variable expected");
      caifora (1);
   }

   ind = get_ind(token);
   if (gate[ind].wiztipo == WIZ_GT_FRMT_STRING && gate[ind].tipo == GATE)
   {
      printf ("Sintax error. Must be a numerical variable");
      find_eol();
      caifora (3);
   }

   // virgula
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error");
      caifora(1);
   }

   get_exp(&fbit);
   bit = (int) fbit;

   val = (int)gate[ind].valor;

   val ^= 1 << bit;

   // se for gate, escreve
   if (gate[ind].tipo == GATE)
   {
      // se tem limite
      if (gate[ind].min < gate[ind].max)
      {
         val = (int)min ((double)val, gate[ind].max);
         val = (int)max ((double)val, gate[ind].min);
      }
      // atualiza db externa
      rc = Wiz5PutGateVal (hook, gate[ind].id, WPGV_WRITE_NOW,
                           (WIZ_GT_VAL) val, 0, 0);
      if (rc != WIZ_NO_ERR)
      {
         printf ("ERROR (%d). In PutGateVal, gate is (%s)",
                  rc, gate[ind].nome);
         caifora (3);
      }

   }
   // atualiza db interna
   gate[ind].valor = (WVAR) val;
}

/*DF-------------------------------------------------------------------------
 * exec_noafter - COMANDO NOAFTER
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: NOAFTER GATE
 */
void exec_noafter (void)
{
   int      ind;
   USHORT   rc;
   WIZ_MSG   msg;

   get_token();
   if (token_type == VARIABLE && *token == '@')
   {
      ind = get_ind(token);
      if (gate[ind].wiztipo != WIZ_GT_FRMT_STRING && gate[ind].tipo == GATE)
      {
         msg.type = NO_AFTER_MSG;
         msg.arg.Gate.Id = gate[ind].id;

         rc = Wiz5PostMsg (hook, hook2, &msg);
         if (rc != WIZ_NO_ERR)
         {
            printf ("Error %d, in PostMsg (NOAFTER).", rc);
            caifora(1);
         }
      }
   }
   else
   {
      fprintf (stdout, "Gate expected");
      fflush (stdout);
      caifora (1);
   }
}

/*DF-------------------------------------------------------------------------
 * exec_readgate - Comando READGATE
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:   READGATE GATE
 */
void exec_readgate ()
{
   int      ind;
   USHORT   rc;
   ULONG    seg;
   USHORT   mseg;

   get_token();
   if (token_type == VARIABLE && *token == '@')
   {
      ind = get_ind(token);
      if (gate[ind].wiztipo != WIZ_GT_FRMT_STRING && gate[ind].tipo == GATE)
      {
         rc = Wiz5GetGateVal (hook, WGGV_SINGLE, gate[ind].id,
                              &gate[ind].valor, &seg, &mseg);
         if (rc != WIZ_NO_ERR)
         {
            fprintf (stdout, "ERROR (%d). In READGATE, gate is (%s)\n",
                        rc, token);
            fflush (stdout);
         }
      }
      else
      {
         fprintf (stdout,"Gate must be numerical");
         caifora(1);
      }
   }
   else
   {
      fprintf (stdout, "Gate name expected");
      caifora(1);
   }
}

/*DF-------------------------------------------------------------------------
 * exec_readblock - Comando READBLOCK
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:   readblock BLOCO
 */
void exec_readblock ()
{
   USHORT   rc;
   WVAR      vpi, bloco;

   get_exp(&vpi);

   // virgula
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error");
      caifora(1);
   }

   get_exp(&bloco);

   rc = Wiz5ReadBlockUpdate (hook, (WIZ_VPI_NUM)vpi, (WIZ_BLOCK_ID)bloco);
   if (rc != WIZ_NO_ERR)
   {
      fprintf (stdout, "ERROR (%d). In READBLOCK\n", rc);
      fflush (stdout);
   }
}


/*DF-------------------------------------------------------------------------
 * exec_reloadmacros - Comando RELOADMACROS
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:   RELOADMACROS filename
 */
void exec_reloadmacros()
{
   USHORT   rc;

   // nome do arquivo
   get_token();

   rc = Wiz5ReloadMacros (hook, token);
   if (rc != WIZ_NO_ERR)
   {
      fprintf (stdout, "ERROR (%d). In RELOADMACROS\n", rc);
      fflush (stdout);
   }
}


/*DF-------------------------------------------------------------------------
 * exec_simulate - Comando SIMULATE
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:   SIMULATE client, gate, valor
 */
void exec_simulate ()
{
   time_t   agora;
   USHORT   rc;
   WIZ_HOOK   cliente;
   int      ind;
   WVAR      valor;
   WIZ_MSG   msg;

   // pega o nome do cliente
   if (ret_string (str1) == FALSE)
   {
      fprintf (stdout,"Invalid client name");
      caifora(1);
   }

   // pega o hook da vitima
   rc = Wiz5GetHook (hook, str1, &cliente);
   if (rc != WIZ_NO_ERR)
   {
      fprintf (stdout, "ERROR (%d). In SIMULATE. Client not found\n", rc);
      fflush (stdout);
      find_eol();
      return;
   }

   // virgula
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error");
      caifora(1);
   }

   // nome do gate (sempre numerico)
   get_token();

   ind = get_ind(token);

   if (!(gate[ind].tipo == GATE && (gate[ind].wiztipo != WIZ_GT_FRMT_STRING)))
   {
      fprintf (stdout,"Invalid gate");
      caifora(1);
   }

   // virgula
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error");
      caifora(1);
   }

   // pega o valor simulado
   get_exp(&valor);

   msg.type = WIZ_GATE_VAL;
   msg.arg.Gate.Id = gate[ind].id;
   msg.arg.Gate.ulSeconds = time(&agora);
   msg.arg.Gate.usMiliseconds = 0;
   msg.arg.Gate.Type.Val = valor;

   rc = Wiz5PostMsg (hook, cliente, &msg);
   if (rc != WIZ_NO_ERR)
   {
      fprintf (stdout, "ERROR (%d). While sending message to client (%s)\n", rc, str1);
      fflush (stdout);
   }
}

/*DF-------------------------------------------------------------------------
 * exec_sendmsg - Comando SENDMSG
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:   SENDMSG CLIENT, MSG
 */
void exec_sendmsg ()
{
   USHORT   rc;
   WIZ_HOOK   cliente;

   // pega o nome do cliente
   if (ret_string (str1) == FALSE)
   {
      fprintf (stdout,"Invalid client name");
      caifora(1);
   }

   // pega o hook da vitima
   rc = Wiz5GetHook (hook, str1, &cliente);
   if (rc != WIZ_NO_ERR)
   {
      fprintf (stdout, "ERROR (%d). In SENDMSG. Client (%s) not found\n", rc, str1);
      fflush (stdout);
      find_eol();
      return;
   }

   // virgula
   get_token();
   if (*token != ',')
   {
      printf ("Sintax error");
      caifora(1);
   }

   // pega a mensagem
   montastr (str1);

#ifndef SEMPOSTBUF
   printf ("vai enviar (%s)\n",str1);
   // envia a mensagem
   rc = Wiz5PostBuf (hook, cliente, GTI_USER_MSG,
                     (WIZ_PBUF)str1, (USHORT)strlen(str1));
   if (rc != WIZ_NO_ERR)
   {
      printf ("Error %d, in PostBuf (SENDMSG command).", rc);
      caifora(1);
   }
#else
   fprintf (stdout, "SENDMSG Not implemented!!\n");
   fflush (stdout);
#endif
}

/*DF-------------------------------------------------------------------------
 * exec_recmsg - Comando RECMSG
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:   RECMSG MSG
 */
void exec_recmsg (char *msg)
{
   fprintf (stdout, "Mensagem recebida\n(%s)\n",msg);
   fflush (stdout);
}


/*DF-------------------------------------------------------------------------
 * montastr - 
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void montastr (char *saida)
{
   WVAR     answer;
   int      len = 0;
   int      var, ok;
   char     *x;
   char     numero[64]; // rascunho para substituir "decimal point"

   x = saida;
   *x = 0;

   do
   {
      get_token();

      switch (token_type)
      {
         case EOL:
         case FINISHED:
            break;

         // literal string
         case QUOTE:
            sprintf (x+len, "%s", token);
            len = strlen(x);
            get_token();
            break;

         case NUMBER:
         case COMMAND:
            // numero ou expressao
            putback();
            get_exp(&answer);
            if (pontodecimal == '.')
            {
               sprintf (x+len, "%g", answer);
            }
            else
            {
               sprintf (numero, "%g", answer);
               {
                  int   jk;
                  int   tn = strlen (numero);
                  for (jk = 0; jk < tn; jk++)
                  {
                     if (numero[jk] == '.')
                     {
                        numero[jk] = pontodecimal;
                        break;
                     }
                  }
                  strcat (x,numero);
               }
            }
            len = strlen(x);
            break;

         case VARIABLE:
            var = get_ind (token);
            // se for string interna
            if (*token == '$')
            {
               sprintf (x+len, "%s", str[var].valor);
               len = strlen(x);
               get_token();
            }
            else
            {
               // se for um string gate
               if (*token == '@')
               {
                  if (gate[var].wiztipo == WIZ_GT_FRMT_STRING)
                  {
                     putback();
                     ok = ret_string(str1);
                     if (ok)
                     {
                        sprintf (x+len, "%s", str1);
                        len = strlen(x);
                        get_token();
                     }
                     break;
                  }
               }
               // e' uma expressao
               putback();
               get_exp(&answer);
               if (pontodecimal == '.')
               {
                  sprintf (x+len, "%g", answer);
               }
               else
               {
                  sprintf (numero, "%g", answer);
                  {
                     int   jk;
                     int   tn = strlen (numero);
                     for (jk = 0; jk < tn; jk++)
                     {
                        if (numero[jk] == '.')
                        {
                           numero[jk] = pontodecimal;
                           break;
                        }
                     }
                     strcat (x,numero);
                  }
               }
               len = strlen(x);
            }
            break;
      } // switch

      if (!(*token == ';' || *token == ','))
      {
         if (tok != EOL && tok!= FINISHED)
         {
            printf ("Missing delimiter ';'");
            caifora (1);
         }
      }
   }
   while (*token == ';' || *token == ',');

   if (!(tok == EOL || tok == FINISHED))
   {
      printf ("Sintax error");
      caifora(1);
   }
}

/*DF-------------------------------------------------------------------------
 * updatesysvar - Atualiza variaveis de sistema
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void updatesysvar (void)
{
   struct tm   *newtime;
   time_t      ltime;

   time (&ltime);
   newtime = localtime(&ltime);

   sprintf (str[_vartime].valor,
            "%02d:%02d:%02d",
            newtime->tm_hour,newtime->tm_min,newtime->tm_sec);

   sprintf (str[_vardate].valor,
            "%02d/%02d/%02d",
            newtime->tm_mday,newtime->tm_mon+1,newtime->tm_year);

   sprintf (str[_vardias].valor,
            "%02d", newtime->tm_mday);
   sprintf (str[_varmess].valor,
            "%02d", newtime->tm_mon+1);
   sprintf (str[_varanos].valor,
            "%02d", newtime->tm_year);
   sprintf (str[_varhoras].valor,
            "%02d", newtime->tm_hour);
   sprintf (str[_varmins].valor,
            "%02d", newtime->tm_min);
   sprintf (str[_varsegs].valor,
            "%02d", newtime->tm_sec);
}

/*DF-------------------------------------------------------------------------
 * TrataOn - Comando ON
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: 
 *   ON [NEWALERT | ACKALERT | ENDALERT | UNACKEDALERT] THEN GOTO LABEL
 */
void TrataOn(void)
{
   int   tipo = 0;
   char  *loc;

   get_token();
   
   switch (tok)
   {
      case NEWALERT:
      case ACKALERT:
      case ENDALERT:
      case UNACKEDALERT:
         tipo = tok;
         break;

      default:
         fprintf (stdout, "Sintax error");
         fflush (stdout);
         caifora(1);
   }

   get_token();

   if (tok != THEN)
   {
      fprintf (stdout, "Sintax error, THEN expected");
      fflush (stdout);
      caifora(1);
   }

   get_token();

   if (tok != GOTO)
   {
      fprintf (stdout, "Sintax error, GOTO expected");
      fflush (stdout);
      caifora(1);
   }

   get_token();

   if (token_type != NUMBER)
   {
      fprintf (stdout, "Sintax error, Label expected");
      fflush (stdout);
      caifora(1);
   }

   loc = find_label(token);
   if (loc == '\0')
   {
      printf ("Undefined label (%s)", token);
      caifora(1);
   }

   switch (tipo)
   {
      case NEWALERT:
         pAlertNew = loc;
         alertnewsupport = 1;
         break;
      case ACKALERT:
         pAlertAck = loc;
         alertacksupport = 1;
         break;
      case ENDALERT:
         pAlertEnd = loc;
         alertendsupport = 1;
         break;
      case UNACKEDALERT:
         pUnAckedAlert = loc;
         unackedsupport = 1;
         break;
   }
}

/*DF-------------------------------------------------------------------------
 * TrataMsgBox - Comando MSGBOX
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: MSGBOX Key, Message, title, flags
 */

void exec_msgbox (void)
{
	int	ok, ind;
	WVAR	flag;

	// pega a variavel de retorno
	get_token();

   if (token_type != VARIABLE || *token == '@' || *token == '$')
   {
      fprintf (stdout, "Sintax error. Internal variable expected");
      caifora(1);
	}

   ind = get_ind(token);

   // virgula
   get_token();
   if (*token != ',')
   {
      fprintf (stdout, "Sintax error");
      caifora(1);
   }

	// pega o texto
	ok = ret_string (str1);
	if (!ok)
	{
		fprintf (stdout, "Invalid text string");
		caifora(3);
	}

   // virgula
   get_token();
   if (*token != ',')
   {
      fprintf (stdout, "Sintax error");
      caifora(1);
   }

	// pega o titulo
	ok = ret_string (str2);
	if (!ok)
	{
		fprintf (stdout, "Invalid caption string");
		caifora(3);
	}

   // virgula
   get_token();
   if (*token != ',')
   {
      fprintf (stdout,"Sintax error");
      caifora(1);
   }

	// pega flags
	get_exp (&flag);

	ok = 0;
#ifdef WIN32
   ok = MessageBox (NULL, str1, str2, (UINT)flag);
#endif
	gate[ind].valor = (WVAR) ok;
}


/*DF-------------------------------------------------------------------------
 * TrataPlay - Comando Play
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: PLAY WAVEFILE
 */

void exec_play (void)
{
	// pega o nome do arquivo
	montastr (str1);

#ifdef WIN32
	sndPlaySound (str1, SND_SYNC);
#endif
}

/*DF-------------------------------------------------------------------------
 * ExecConsoleTitle - Comando CONSOLETITLE
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: CONSOLETITLE
 */

void execconsoletitle (void)
{
	// pega o nome do arquivo
	montastr (str1);

#ifdef WIN32
	SetConsoleTitle (str1);
#endif
}

/*DF-------------------------------------------------------------------------
 * decimalpoint - Comando DECIMALPOINT
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao: DECIMALPOINT ","
 */
void decimalpoint (void)
{
	get_token();
	if (token_type != QUOTE)
   {
      printf ("Sintax error. String expected");
      caifora(1);
   }
   pontodecimal = *token;
}



/*DF-------------------------------------------------------------------------
 * UpdateAlertTime - Atualiza variaveis de sistema $alerttime e $alertdate
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *										 
 * valor de retorno:
 *
 * descricao:
 */
void UpdateAlertTime (time_t inicio, USHORT milisec)
{
	char		mes[4];
	int		m;

	// alerttime "hh:mm:ss:mmm"
	strcpy  (str1, ctime(&inicio));
	strupr  (str1);
	strncpy (str2, &str1[11], 8);
	str2[8] = '\0';
	sprintf (str[_alerttime].valor, "%s.%03d", str2, milisec);

	// alertdate "dd:mm:yyyy"
	str2[0] = '\0';
	strncpy (mes, &str1[4], 3);
	mes[3] = 0;

	switch (mes[0])
	{
		// ANIVERSARIO DO BRUNINHO
		case 'F':
			m = 2;
			break;
		case 'S':
			m = 9;
			break;
		case 'O':
			m = 10;
			break;
		case 'N':
			m = 11;
			break;
		case 'D':
			m = 12;
			break;
		default:
			// ANIVERSARIO DA SILVANA
			if (strcmp (mes, "JAN") == 0)
				m = 1;
			else
			if (strcmp (mes, "MAR") == 0)
				m = 1;
			else
			if (strcmp (mes, "APR") == 0)
				m = 4;
			else
			if (strcmp (mes, "MAY") == 0)
				m = 5;
			else
			if (strcmp (mes, "JUN") == 0)
				m = 6;
			else
			// MEU QUERIDO ANIVERSARIO
			if (strcmp (mes, "JUL") == 0)
				m = 7;
			else
			if (strcmp (mes, "AUG") == 0)
				m = 8;
			else
				m = 0;
			break;
	}

	// move o dia
	strncpy (str2, &str1[8], 2);

	sprintf (&str2[2], "/%02d", m);
	str2[5] = '/';
	str2[6] = '\0';
	strncpy (&str2[6], &str1[20], 4);
	strcpy (str[_alertdate].valor, str2);
}

/*DF-------------------------------------------------------------------------
 * TrataNewAlert - Trata novos alarmes
 *
 * parametros:
 * nome              tipo             e/s    descricao
 *
 * valor de retorno:
 *
 * descricao:
 */
void TrataAlert (WIZ_MSG *msg)
{
   WIZ_ALERT   alert;
   USHORT      rc;
	
   // se mudou o numero de alarmes nao reconhecidos
   if (msg->type == WIZ_ALERT_UNACK)
   {
      // atualiza UNACKEDALERTS
      gate[_unackedalert].valor = msg->arg.Alert.UnAckedCnt;

      prog = pUnAckedAlert;
        ExecutaLinha();
      return;
   }

   // pega parametros do alarme
   rc = Wiz5GetAlert (hook, msg->arg.Alert.AlertId, &alert);
   if (rc != 0)
   {
      fprintf (stdout, "Error %d in Wiz5GetAlert\n", rc);
      fflush (stdout);
      return ;
   }

   // atualiza variaveis de alarme
   // $ALERTTEXT, $ALERTFAMILY, ALERTZONE
   // ALERTSEV, ALERTID

   gate[_alertid].valor   = (WVAR)msg->arg.Alert.AlertId;
   gate[_alertsev].valor  = (WVAR)alert.usSeverity;
   gate[_alertzone].valor = (WVAR)alert.usZone;
   gate[_class].valor     = (WVAR)alert.ulClass;
   strcpy (str[_alerttext  ].valor, alert.szText);
   strcpy (str[_alertfamily].valor, alert.szFamily);

   if ((msg->arg.Alert.Cause & WIZ_START_ALERT) && alertnewsupport)
   {
		UpdateAlertTime (alert.Start.SecondsSince1970,
							  alert.Start.MiliSeconds);
      prog = pAlertNew;
      ExecutaLinha();
   }

   if ((msg->arg.Alert.Cause & WIZ_ACK_ALERT) && alertacksupport)
   {
		UpdateAlertTime (alert.Ack.SecondsSince1970,
							  alert.Ack.MiliSeconds);
      prog = pAlertAck;
      ExecutaLinha();
   }

   if ((msg->arg.Alert.Cause & WIZ_END_ALERT) && alertendsupport)
   {
		UpdateAlertTime (alert.End.SecondsSince1970,
							  alert.End.MiliSeconds);
      prog = pAlertEnd;
      ExecutaLinha();
   }
}

///////////////////////////////////////////////////
void *RetMsgName (WIZ_MSG_TYPE tipo)
{
   int   i;
   for (i = 0; MsgDesc[i].nome; i++)
   {
      if (tipo == MsgDesc[i].tipo)
         return MsgDesc[i].nome;
   }
   return "Unknown Message";
}

///////////////////////////////////////////////////
void usage (void)
{
   printf ("Usage: SCRIPT filename [-pNNNNNN] [-b] [-t] [-d1] [-d2]\n");
   printf ("where:\n");
   printf ("      filename - Full file name to be executed.\n");
   printf ("      -pNNNNNN - Password (e.g. -p123456).\n");
   printf ("      -b       - Block IF ELSE ENDIF disabled (old version source).\n");
   printf ("      -t       - Force trace.\n");
   printf ("      -d1      - Debug messages.\n");
   printf ("      -d2      - Debug gates.\n\a");
}
