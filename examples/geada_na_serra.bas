REM Geada na Serra. A turn-based greenhouse game for a 40-column terminal.
REM Thermostat control adapted from Carlos Tangerino's mpBASIC example:
REM https://github.com/Tangerino/mpBASIC/blob/4d816b4dc935b0b8f32deef3d24a2dcca25f5bfc/examples/thermostat.bas

PRINT "GEADA NA SERRA\n"
PRINT "Meia-noite no viveiro. Voce tem 3 cargas\n"
PRINT "para salvar as mudas ate as 06h.\n\n"
GOSUB 700
PRINT "\n1  Baixada       2  Encosta\n"
100
INPUT "Escolha o posto (0 sai): ", $POSTO
IF $POSTO = "0" THEN GOTO 900
IF $POSTO <> "1" AND $POSTO <> "2" THEN GOTO 100

TEMP = 8
CARGAS = 3
RELE = 0
FOR HORA = 1 TO 6
    REM Forecast: degrees lost in the coming hour at each station.
    QUEDA = 1
    IF $POSTO = "1" THEN
        IF HORA = 3 THEN QUEDA = 3
        IF HORA = 4 THEN QUEDA = 4
        IF HORA = 6 THEN QUEDA = 2
    ELSE
        IF HORA = 1 OR HORA = 5 THEN QUEDA = 2
        IF HORA = 2 OR HORA = 6 THEN QUEDA = 4
    ENDIF

    PRINT "\n0", HORA - 1, "h | Estufa ", TEMP, " C | Cargas ", CARGAS, "/3\n"
    IF RELE THEN PRINT "Rele ligado. " ELSE PRINT "Rele desligado. "
    PRINT "Queda prevista: ", QUEDA, " C\n"

200
    INPUT "Ajuste [5/9] (? ajuda, 0 sai): ", $ESCOLHA
    IF $ESCOLHA = "0" THEN GOTO 900
    IF $ESCOLHA = "?" THEN
        GOSUB 700
        GOTO 200
    ENDIF
    IF $ESCOLHA <> "5" AND $ESCOLHA <> "9" THEN
        PRINT "Escolha 5 ou 9 graus.\n"
        GOTO 200
    ENDIF
    AJUSTE = 5
    IF $ESCOLHA = "9" THEN AJUSTE = 9

    REM Sample once per turn, with the original thermostat's half-degree band.
    IF TEMP < AJUSTE - 0.5 THEN RELE = 1
    IF TEMP > AJUSTE + 0.5 THEN RELE = 0
    IF CARGAS = 0 THEN RELE = 0
    IF RELE THEN
        TEMP = TEMP + 4
        CARGAS = CARGAS - 1
        PRINT "Aquecedor +4 C. "
    ENDIF
    TEMP = TEMP - QUEDA
    PRINT "Fim da hora: ", TEMP, " C.\n"
    IF CARGAS = 0 THEN RELE = 0
    IF TEMP < 4 THEN
        PRINT "GEADA! O frio venceu nesta noite.\n"
        END
    ENDIF
    IF TEMP > 10 THEN
        PRINT "CALOR! A bandeja aqueceu demais.\n"
        END
    ENDIF
NEXT

PRINT "\n06h | AMANHECEU! As mudas sobreviveram.\n"
PRINT "Reserva ao amanhecer: ", CARGAS, "/3.\n"
END

700
PRINT "Mantenha a bandeja entre 4 e 10 C.\n"
PRINT "Escolha o ajuste do termostato: 5 ou 9.\n"
PRINT "Abaixo do ajuste, liga; acima, desliga.\n"
PRINT "No ajuste exato, o rele mantem o estado.\n"
PRINT "Ligado: gasta 1 carga e soma 4 C.\n"
PRINT "Depois o vento retira a queda prevista.\n"
RETURN

900
PRINT "Plantao encerrado.\n"
END
