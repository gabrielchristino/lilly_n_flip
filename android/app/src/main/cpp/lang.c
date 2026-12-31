/* Portugues e ingles (so no Android). Incluido por port.c antes de gba/main.c: os textos do jogo passam por
   label(), que troca a frase na hora de desenhar. # = numero, @ = nome (fica igual), $ = parte tambem traduzida. */
static int system_pt, forced;           /* forced: 0 = idioma do celular, 1 = ingles, 2 = portugues */
static int portuguese(void) { return forced ? forced == 2 : system_pt; }

static const char *const phrases[][2] = {
    /* menu */
    { "STAGES", "FASES" }, { "ENDLESS", "SEM FIM" }, { "BEST", "RECORDE" }, { "NO BOSSES", "SEM CHEFES" }, { "JUST SURVIVE", "SÓ SOBREVIVA" },
    { "TONGUE+", "LÍNGUA+" }, { "JUMP+", "PULO+" }, { "SOUND", "SOM" }, { "MUSIC", "MÚSICA" }, { "HAT", "CHAPÉU" }, { "FRIENDS", "AMIGOS" },
    { "CHALLENGES", "DESAFIOS" }, { "L:SOUND", "L:SOM" }, { "R:MUSIC", "R:MÚSICA" }, { "SELECT:CHALLENGES", "SELECT:DESAFIOS" }, { "B:HAT", "B:CHAPÉU" },
    { "TUTORIAL            ABOUT", "TUTORIAL            SOBRE" },
    { "START:TUTORIAL  SELECT:ABOUT", "START:TUTORIAL  SELECT:SOBRE" },
    /* partida */
    { "PAUSED", "PAUSA" }, { "SURVIVE AS LONG AS YOU CAN", "SOBREVIVA O QUANTO PUDER" }, { "STAGE #", "FASE #" }, { "STAGE #  BEST #", "FASE #  RECORDE #" },
    { "CATCH # FLIES", "PEGUE # MOSCAS" }, { "BONUS +#", "BÔNUS +#" }, { "BONUS +#  NEW BEST!", "BÔNUS +#  NOVO RECORDE!" }, { "STAGE CLEAR!", "FASE COMPLETA!" },
    { "MORNING", "MANHÃ" }, { "AFTERNOON", "TARDE" }, { "SUNSET", "PÔR DO SOL" }, { "DUSK", "ANOITECER" }, { "NIGHT", "NOITE" },
    { "SC", "PT" }, { "LV#", "NV#" }, { "S# #/#", "F# #/#" },
    { "BOSS: USE YOUR TONGUE ON THE CROC", "CHEFE: USE A LÍNGUA NO JACARÉ" }, { "BOSS: HIT THE HERON WHEN IT IS STUCK", "CHEFE: ACERTE A GARÇA PRESA" },
    { "BOSS: HIT THE TURTLE'S HEAD", "CHEFE: ACERTE A CABEÇA DA TARTARUGA" }, { "BOSS: HIT IT WHEN ITS TONGUE IS OUT", "CHEFE: ACERTE QUANDO ELE ATACAR" },
    { "SHIELD!", "ESCUDO!" }, { "LONG TONGUE!", "LÍNGUA LONGA!" }, { "FLY MAGNET!", "ÍMÃ DE MOSCAS!" },
    { "AIR CATCH: DOUBLE POINTS", "PEGOU NO AR: PONTOS EM DOBRO" }, { "NICE! YOU KNOCKED THE LOG AWAY", "BOA! VOCÊ REBATEU O TRONCO" },
    { "WIND >>>", "VENTO >>>" }, { "<<< WIND", "<<< VENTO" }, { "RIVAL STOLE YOUR FLY!", "O RIVAL ROUBOU SUA MOSCA!" }, { "NEAR MISS! BONUS", "POR POUCO! BÔNUS" },
    { "DRAGONFLY: 30 POINTS + SLOW MOTION", "LIBÉLULA: 30 PONTOS + CÂMERA LENTA" }, { "GRAB THE BUBBLE WITH YOUR TONGUE", "PEGUE A BOLHA COM A LÍNGUA" }, { "KEEP THE LILY PAD BALANCED", "MANTENHA A FOLHA EQUILIBRADA" },
    /* tutorial */
    { "TAP > TO JUMP RIGHT", "TOQUE EM > PARA PULAR" }, { "PRESS RIGHT TO JUMP", "APERTE DIREITA PARA PULAR" }, { "YOUR WEIGHT TILTS THE PAD!", "SEU PESO INCLINA A FOLHA!" },
    { "NOW TAP < TO BALANCE", "AGORA TOQUE EM < PARA EQUILIBRAR" }, { "NOW JUMP LEFT TO BALANCE", "AGORA PULE PARA A ESQUERDA" },
    { "TAP TONGUE TO CATCH THE FLY", "TOQUE EM LÍNGUA PARA PEGAR A MOSCA" }, { "PRESS A TO CATCH THE FLY", "APERTE A PARA PEGAR A MOSCA" }, { "HOLD UP + A TO AIM UP", "SEGURE CIMA E APERTE A" },
    { "A LOG IS FALLING!", "UM TRONCO ESTÁ CAINDO!" }, { "WELL DONE! YOU'RE READY", "MUITO BEM! VOCÊ JÁ SABE JOGAR" }, { "TAP SKIP TO END THE TUTORIAL", "AVANÇAR: ENCERRA O TUTORIAL" },
    { "SELECT: SKIP TUTORIAL", "SELECT: ENCERRA O TUTORIAL" }, { "WATCH THE BAR AT THE TOP", "OLHE A BARRA LÁ EM CIMA" }, { "DON'T LET THE PAD FLIP", "NÃO DEIXE A FOLHA VIRAR" },
    { "FLIES GIVE POINTS AND HEARTS", "MOSCAS DÃO PONTOS E VIDAS" }, { "YOUR TONGUE CANNOT REACH FAR AWAY", "A LÍNGUA NÃO ALCANÇA MUITO LONGE" },
    { "THE SHADOW SHOWS WHERE IT LANDS", "A SOMBRA MOSTRA ONDE ELE VAI CAIR" }, { "OUCH! JUMP AWAY FROM THE SHADOW", "AI! PULE PARA LONGE DA SOMBRA" },
    { "NOW SURVIVE AS LONG AS YOU CAN", "AGORA SOBREVIVA O QUANTO PUDER" }, { "CATCH # FLIES TO MEET THE BOSS", "PEGUE # MOSCAS E VEJA O CHEFE" }, { "GREAT!", "ÓTIMO!" },
    /* fim e recordes */
    { "POINTS: #", "PONTOS: #" }, { "LEVEL #", "NÍVEL #" }, { "YOU'VE FLIPPED!", "FIM DE JOGO!" }, { "NEW BEST!", "NOVO RECORDE!" },
    { "TAP TO CONTINUE", "TOQUE PARA SEGUIR" }, { "PRESS A", "APERTE A" }, { "NEW HIGH SCORE", "NOVO RECORDE" }, { "INITIALS:", "INICIAIS:" },
    { "TAP THE LETTERS", "TOQUE NAS LETRAS" }, { "A:CHOOSE  B:ERASE", "A:ESCOLHE  B:APAGA" },
    /* desafios e chapeus */
    { "NEW HAT: $!", "CHAPÉU NOVO: $!" }, { "HAT: $", "CHAPÉU: $" }, { "NONE", "NENHUM" }, { "CROWN", "COROA" }, { "TOP HAT", "CARTOLA" }, { "FLOWER", "FLOR" }, { "CAP", "BONÉ" },
    { "HEADBAND", "FAIXA" }, { "WIZARD", "MAGO" },
    { "CATCH 3 GOLDEN FLIES IN ONE GAME", "3 MOSCAS DOURADAS NUMA PARTIDA" }, { "BEAT A BOSS WITHOUT GETTING HIT", "VENÇA UM CHEFE SEM LEVAR DANO" }, { "REACH STAGE 4 WITHOUT POWER-UPS", "CHEGUE À FASE 4 SEM USAR PODERES" },
    { "REACH COMBO X5", "CHEGUE AO COMBO X5" }, { "5 NEAR MISSES IN ONE GAME", "5 DESVIOS POR POUCO NUMA PARTIDA" }, { "REACH STAGE 6", "CHEGUE À FASE 6" },
    /* sobre */
    { "ABOUT & THANKS", "SOBRE & AGRADECIMENTOS" }, { "CREATED BY GABRIEL CHRISTINO", "CRIADO POR GABRIEL CHRISTINO" }, { "AN INDEPENDENT MAKER DRIVEN BY", "MAKER INDEPENDENTE COM MUITA" },
    { "CURIOSITY AND SMALL EXPERIMENTS", "CURIOSIDADE E PEQUENOS PROJETOS" }, { "FROM ARDUINO AND C TO WEB PAGES,", "DO ARDUINO E C ÀS PÁGINAS WEB," },
    { "ALWAYS LEARNING, BUILDING", "SEMPRE APRENDENDO, CRIANDO" }, { "AND DISCOVERING SOMETHING NEW", "E DESCOBRINDO ALGO NOVO" },
    { "SPECIAL THANKS TO MY FAMILY", "AGRADEÇO À MINHA FAMÍLIA" }, { "FOR YOUR SUPPORT, YOUR IDEAS", "PELO APOIO, PELAS IDEIAS" },
    { "AND FOR BEING PART OF MY LIFE", "E POR FAZER PARTE DA MINHA VIDA" }, { "PRESS ANY BUTTON", "APERTE UM BOTÃO" },
    /* amigos */
    { "TURN ON", "LIGAR" }, { "TURN OFF", "DESLIGAR" }, { "SIGN IN", "ENTRAR" }, { "SHOW FRIENDS", "VER AMIGOS" },
    { "TRY AGAIN", "TENTAR DE NOVO" }, { "BACK", "VOLTAR" }, { "INVITE", "CONVIDAR" }, { "YOU", "VOCÊ" },
    { "INVITE A FRIEND TO COMPETE!", "CONVIDE UM AMIGO PARA COMPETIR!" }, { "YOU ARE IN THE LEAD!", "VOCÊ ESTÁ NA FRENTE!" },
    { "# POINTS TO PASS @", "# PARA PASSAR @" }, { "# TO PASS @", "# PARA PASSAR @" }, { "YOU PASSED @!", "VOCÊ PASSOU @!" }, { "@: # TO GO", "@: FALTAM #" },
    { "@ PASSED YOU!", "@ PASSOU VOCÊ!" },
    { "SEE YOUR FRIENDS' BEST SCORES", "VEJA OS RECORDES DOS AMIGOS" }, { "AND TRY TO BEAT THEM!", "E TENTE BATER TODOS!" }, { "USES GOOGLE PLAY GAMES", "USA O GOOGLE PLAY GAMES" },
    { "LOADING...", "CARREGANDO..." }, { "SIGN IN TO GOOGLE PLAY GAMES", "ENTRE NO GOOGLE PLAY GAMES" }, { "TO SEE YOUR FRIENDS", "PARA VER SEUS AMIGOS" },
    { "PLAY GAMES NEEDS YOUR OK", "O PLAY GAMES PRECISA DO SEU OK" }, { "TO SHOW YOUR FRIENDS HERE", "PARA MOSTRAR OS AMIGOS AQUI" },
    { "COULD NOT OPEN PLAY GAMES", "NÃO DEU PARA ABRIR O PLAY GAMES" }, { "CHECK THE CONNECTION", "CONFIRA A INTERNET" },
    { "TURN ON THE FRIENDS RANKING", "LIGAR O RANKING DE AMIGOS" }, { "INVITE A FRIEND", "CONVIDAR UM AMIGO" }, { "FRIEND INVITE", "CONVITE DE AMIGO" },
    { "FRIENDS WILL SEE YOUR PLAY", "OS AMIGOS VÃO VER SEU NOME DO" }, { "GAMES NAME AND BEST SCORES", "PLAY GAMES E SEUS RECORDES" },
    { "ANYONE WITH YOUR LINK SEES", "QUEM TIVER O LINK VAI VER" }, { "YOUR PLAY GAMES NAME", "SEU NOME DO PLAY GAMES" },
    { "SOMEONE SENT YOU A LINK", "ALGUÉM MANDOU UM LINK" }, { "TO BECOME FRIENDS", "PARA VOCÊS SEREM AMIGOS" }, { "ONLY ADD PEOPLE YOU KNOW", "SÓ ADICIONE QUEM VOCÊ CONHECE" },
    { "ADULT: TYPE THE ANSWER", "ADULTO: DIGITE O RESULTADO" }, { "WRONG! TRY THIS ONE", "ERROU! TENTE ESTA" } };

typedef struct { const char *s; int n; } Part;
static int match(const char *p, const char *s, Part *part) {
    for (; *p; p++, s++) {
        if (*p == '#') {
            part->s = s;
            while (*s >= '0' && *s <= '9') s++;
            part->n = s - part->s;
            return part->n && match(p + 1, s, part + 1);
        }
        if (*p == '@' || *p == '$') {
            part->s = s;
            for (part->n = 1; s[part->n - 1]; part->n++) if (match(p + 1, s + part->n, part + 1)) return 1;
            return 0;
        }
        if (*p != *s) return 0;
    }
    return !*s;
}
/* A tabela esta em UTF-8; a fonte usa um byte por letra (Latin-1), para text_width continuar certo. */
static const char *translate(const char *s) {
    static char ring[4][80];
    static int turn;
    Part part[4];
    if (!portuguese()) return s;
    for (unsigned i = 0; i < sizeof phrases / sizeof *phrases; i++) if (match(phrases[i][0], s, part)) {
        char *out = ring[turn++ & 3];
        int n = 0, k = 0;
        for (const unsigned char *p = (const unsigned char *)phrases[i][1]; *p && n < 79; p++) {
            if (*p == '#' || *p == '@' || *p == '$') {
                char piece[40];
                int size = part[k].n < 39 ? part[k].n : 39;
                memcpy(piece, part[k++].s, size); piece[size] = 0;
                const char *t = piece;
                if (*p == '$') for (unsigned j = 0; j < sizeof phrases / sizeof *phrases; j++) if (!strcmp(phrases[j][0], piece)) t = phrases[j][1];
                for (; *t && n < 79; t++) {
                    if ((*t & 0xE0) == 0xC0) { out[n++] = (t[0] & 3) << 6 | (t[1] & 63); t++; }
                    else out[n++] = *t;
                }
            } else if ((*p & 0xE0) == 0xC0) { out[n++] = (*p & 3) << 6 | (p[1] & 63); p++; }
            else out[n++] = *p;
        }
        out[n] = 0;
        return out;
    }
    return s;
}
