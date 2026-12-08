# Dark Souls: puntos repetibles en habilidades

Con la habilidad ya aprendida, cada punto extra aumenta su **efecto base** según una curva que se va aplanando (hasta 99 puntos): `bono(n) = 275 % × (1 − e^(−n/40)) / (1 − e^(−99/40))`.

| Puntos | 1 | 5 | 10 | 25 | 50 | 75 | 99 |
|---|---|---|---|---|---|---|---|
| Bono sobre la base | +7 % | +35 % | +66 % | +140 % | +214 % | +254 % | +275 % |

Las columnas de la tabla siguiente son el efecto total (base más bono), antes de los límites.

| # | Habilidad (nombre interno) | Efecto base | Con 1 punto | Con 25 | Con 99 |
|---|---|---|---|---|---|
| 1 | grip | ataque +5 % | +5,37 % | +11,98 % | +18,75 % |
| 2 | carapace | ataque +15 % | +16,11 % | +35,93 % | +56,25 % |
| 3 | warlord | ataques fuertes +10 % | +10,74 % | +23,95 % | +37,5 % |
| 4 | stab | puñalada por la espalda +0,25 | +0,27 | +0,6 | +0,94 |
| 5 | cunning (Astucia) | crítico +10 | +10,74 | +23,95 | +37,5 |
| 6 | exploit | daño crítico 3 % por punto de agilidad | +3,22 % | +7,19 % | +11,25 % |
| 7 | razor | ruina de armadura +10 | +10,74 | +23,95 | +37,5 |
| 8 | ruin | ruina mágica +20 | +21,48 | +47,91 | +75 |
| 9 | fate | ruina mágica 1 % por punto de suerte | +1,07 % | +2,4 % | +3,75 % |
| 10 | spirit | magia de luz +10 % | +10,74 % | +23,95 % | +37,5 % |
| 11 | heart | magia oscura +10 % | +10,74 % | +23,95 % | +37,5 % |
| 12 | affliction | alteraciones +20 | +21,48 | +47,91 | +75 |
| 13 | tough | daño físico recibido −10 % | −10,74 % | −23,95 % | −37,5 % |
| 14 | iron | daño mágico recibido −10 % | −10,74 % | −23,95 % | −37,5 % |
| 15 | muscle | vida máxima +10 % | +10,74 % | +23,95 % | +37,5 % |
| 16 | juggernaut | vida máxima +50 | +53,71 | +119,77 | +187,5 |
| 17 | regenerate | regeneración de vida +1 | +1,07 | +2,4 | +3,75 |
| 18 | recovery | regeneración de vida +1 | +1,07 | +2,4 | +3,75 |
| 19 | l_shield | curación +20 % | +21,48 % | +47,91 % | +75 % |
| 20 | wisdom | maná máximo +10 % | +10,74 % | +23,95 % | +37,5 % |
| 21 | attuned | regeneración de maná +1 | +1,07 | +2,4 | +3,75 |
| 22 | efficiency | coste de maná −10 % | −10,74 % | −23,95 % | −37,5 % |
| 23 | steal | robo de maná +1 | +1,07 | +2,4 | +3,75 |
| 24 | leech | robo con hechizos +0,1 | +0,11 | +0,24 | +0,38 |
| 25 | sage | inteligencia +3 | +3,22 | +7,19 | +11,25 |
| 26 | command | asistencia +20 % | +21,48 % | +47,91 % | +75 % |
| 27 | tenacity | ataque cuerpo a cuerpo +15 % | +16,11 % | +35,93 % | +56,25 % |
| 28 | monk | ataque cuerpo a cuerpo +15 % | +16,11 % | +35,93 % | +56,25 % |
| 29 | shatter | ruina de armadura al golpear +5 | +5,37 | +11,98 | +18,75 |
| 30 | finisher | remates +25 % | +26,85 % | +59,89 % | +93,75 % |
| 31 | empower | bono de empower_on +0,4 al multiplicador | +0,43 | +0,96 | +1,5 |
| 32 | greater | probabilidad de alteración +20 | +21,48 | +47,91 | +75 |
| 33 | void | daño de vacío: bono +20 % del valor base | +21,48 % | +47,91 % | +75 % |
| 34 | lord | vida de las invocaciones +25 % | +26,85 % | +59,89 % | +93,75 % |
| 35 | flinch | probabilidad según la suerte (ataques) | base ×1,07 | base ×2,4 | base ×3,75 |
| 36 | ind | probabilidad según la suerte (magia) | base ×1,07 | base ×2,4 | base ×3,75 |

- En Dark Souls, la reducción de daño y la de coste de maná (equipo incluido) se limitan al 80 %.
- Las 27 a 36 son de combate: su bono se aplica solo en el momento de atacar o recibir el golpe.
- Sin puntos extra: bane, b_shield, berserker, reckoning, loyal, soldier, templar, snipe y chi (el juego las usa de forma que escalarlas podría romperlas, dar inmunidad o no cambiaría nada), y las que solo activan una acción.
- Los extras se guardan al guardar la partida, en `save/darksouls_skills.txt`, y se heredan al empezar otra vuelta desde esa partida.
