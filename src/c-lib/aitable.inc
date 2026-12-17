static const struct aiComponent spec_N1_4[]                                                         = { COMP( N, 1, 4,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_N1_6[]                                                         = { COMP( N, 1, 6,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_N1_8[]                                                         = { COMP( N, 1, 8,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_N1_10[]                                                        = { COMP( N, 1,10,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_N1_12_nozeroprefix[]                                           = { COMP( N, 1,12,MAN,nozeroprefix,_,_ ),              SPEC_END };
static const struct aiComponent spec_N1_15[]                                                        = { COMP( N, 1,15,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_N1__X1__X1__X1_importeridx[]                                   = { COMP( N, 1, 1,MAN,_,_,_ ),                         COMP( X, 1, 1,MAN,_,_,_ ),                         COMP( X, 1, 1,MAN,_,_,_ ),                         COMP( X, 1, 1,MAN,importeridx,_,_ ),               SPEC_END };
static const struct aiComponent spec_N1_iso5218[]                                                   = { COMP( N, 1, 1,MAN,iso5218,_,_ ),                   SPEC_END };
static const struct aiComponent spec_N1_yesno[]                                                     = { COMP( N, 1, 1,MAN,yesno,_,_ ),                     SPEC_END };
static const struct aiComponent spec_N1_zero__N13_csum_gcppos1__X1_16o[]                            = { COMP( N, 1, 1,MAN,zero,_,_ ),                      COMP( N,13,13,MAN,csum,gcppos1,_ ),                COMP( X, 1,16,OPT,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_N2[]                                                           = { COMP( N, 2, 2,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_N2_mediatype[]                                                 = { COMP( N, 2, 2,MAN,mediatype,_,_ ),                 SPEC_END };
static const struct aiComponent spec_N3_iso3166[]                                                   = { COMP( N, 3, 3,MAN,iso3166,_,_ ),                   SPEC_END };
static const struct aiComponent spec_N3_iso3166999__X1_27[]                                         = { COMP( N, 3, 3,MAN,iso3166999,_,_ ),                COMP( X, 1,27,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_N3_iso3166__N3o_iso3166__N3o_iso3166__N3o_iso3166__N3o_iso3166[] = { COMP( N, 3, 3,MAN,iso3166,_,_ ),                   COMP( N, 3, 3,OPT,iso3166,_,_ ),                   COMP( N, 3, 3,OPT,iso3166,_,_ ),                   COMP( N, 3, 3,OPT,iso3166,_,_ ),                   COMP( N, 3, 3,OPT,iso3166,_,_ ),                   SPEC_END };
static const struct aiComponent spec_N3_iso3166__X1_9[]                                             = { COMP( N, 3, 3,MAN,iso3166,_,_ ),                   COMP( X, 1, 9,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_N3_iso4217__N1_15[]                                            = { COMP( N, 3, 3,MAN,iso4217,_,_ ),                   COMP( N, 1,15,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_N4[]                                                           = { COMP( N, 4, 4,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_N4_nonzero__N5_nonzero__N3_nonzero__N1_winding__N1[]           = { COMP( N, 4, 4,MAN,nonzero,_,_ ),                   COMP( N, 5, 5,MAN,nonzero,_,_ ),                   COMP( N, 3, 3,MAN,nonzero,_,_ ),                   COMP( N, 1, 1,MAN,winding,_,_ ),                   COMP( N, 1, 1,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_N6[]                                                           = { COMP( N, 6, 6,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_N6__X1o_hyphen[]                                               = { COMP( N, 6, 6,MAN,_,_,_ ),                         COMP( X, 1, 1,OPT,hyphen,_,_ ),                    SPEC_END };
static const struct aiComponent spec_N6_yymmd0[]                                                    = { COMP( N, 6, 6,MAN,yymmd0,_,_ ),                    SPEC_END };
static const struct aiComponent spec_N6_yymmd0__N4_hhmi[]                                           = { COMP( N, 6, 6,MAN,yymmd0,_,_ ),                    COMP( N, 4, 4,MAN,hhmi,_,_ ),                      SPEC_END };
static const struct aiComponent spec_N6_yymmdd[]                                                    = { COMP( N, 6, 6,MAN,yymmdd,_,_ ),                    SPEC_END };
static const struct aiComponent spec_N6_yymmdd__N2_hh__N2o_mi__N2o_ss[]                             = { COMP( N, 6, 6,MAN,yymmdd,_,_ ),                    COMP( N, 2, 2,MAN,hh,_,_ ),                        COMP( N, 2, 2,OPT,mi,_,_ ),                        COMP( N, 2, 2,OPT,ss,_,_ ),                        SPEC_END };
static const struct aiComponent spec_N6_yymmdd__N4_hhmi[]                                           = { COMP( N, 6, 6,MAN,yymmdd,_,_ ),                    COMP( N, 4, 4,MAN,hhmi,_,_ ),                      SPEC_END };
static const struct aiComponent spec_N6_yymmdd__N4o_hhmi[]                                          = { COMP( N, 6, 6,MAN,yymmdd,_,_ ),                    COMP( N, 4, 4,OPT,hhmi,_,_ ),                      SPEC_END };
static const struct aiComponent spec_N6_yymmdd__N6o_yymmdd[]                                        = { COMP( N, 6, 6,MAN,yymmdd,_,_ ),                    COMP( N, 6, 6,OPT,yymmdd,_,_ ),                    SPEC_END };
static const struct aiComponent spec_N8_yyyymmdd[]                                                  = { COMP( N, 8, 8,MAN,yyyymmdd,_,_ ),                  SPEC_END };
static const struct aiComponent spec_N8_yyyymmdd__N4_hhmi[]                                         = { COMP( N, 8, 8,MAN,yyyymmdd,_,_ ),                  COMP( N, 4, 4,MAN,hhmi,_,_ ),                      SPEC_END };
static const struct aiComponent spec_N10_latitude__N10_longitude[]                                  = { COMP( N,10,10,MAN,latitude,_,_ ),                  COMP( N,10,10,MAN,longitude,_,_ ),                 SPEC_END };
static const struct aiComponent spec_N13[]                                                          = { COMP( N,13,13,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_N13_csum_gcppos1[]                                             = { COMP( N,13,13,MAN,csum,gcppos1,_ ),                SPEC_END };
static const struct aiComponent spec_N13_csum_gcppos1__N1_12o[]                                     = { COMP( N,13,13,MAN,csum,gcppos1,_ ),                COMP( N, 1,12,OPT,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_N13_csum_gcppos1__X1_17o[]                                     = { COMP( N,13,13,MAN,csum,gcppos1,_ ),                COMP( X, 1,17,OPT,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_N14_csum_gcppos2[]                                             = { COMP( N,14,14,MAN,csum,gcppos2,_ ),                SPEC_END };
static const struct aiComponent spec_N14_csum_gcppos2__N4_pieceoftotal[]                            = { COMP( N,14,14,MAN,csum,gcppos2,_ ),                COMP( N, 4, 4,MAN,pieceoftotal,_,_ ),              SPEC_END };
static const struct aiComponent spec_N15[]                                                          = { COMP( N,15,15,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_N17_csum_gcppos1[]                                             = { COMP( N,17,17,MAN,csum,gcppos1,_ ),                SPEC_END };
static const struct aiComponent spec_N18__N1_2o[]                                                   = { COMP( N,18,18,MAN,_,_,_ ),                         COMP( N, 1, 2,OPT,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_N18_csum_gcppos1[]                                             = { COMP( N,18,18,MAN,csum,gcppos1,_ ),                SPEC_END };
static const struct aiComponent spec_N18_csum_gcppos2[]                                             = { COMP( N,18,18,MAN,csum,gcppos2,_ ),                SPEC_END };
static const struct aiComponent spec_N32[]                                                          = { COMP( N,32,32,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_X1_2[]                                                         = { COMP( X, 1, 2,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_X1_3[]                                                         = { COMP( X, 1, 3,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_X1_4_packagetype[]                                             = { COMP( X, 1, 4,MAN,packagetype,_,_ ),               SPEC_END };
static const struct aiComponent spec_X1_10[]                                                        = { COMP( X, 1,10,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_X1_12[]                                                        = { COMP( X, 1,12,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_X1_20[]                                                        = { COMP( X, 1,20,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_X1_25[]                                                        = { COMP( X, 1,25,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_X1_25_csumalpha_gcppos1[]                                      = { COMP( X, 1,25,MAN,csumalpha,gcppos1,_ ),           SPEC_END };
static const struct aiComponent spec_X1_25_csumalpha_gcppos1_hasnondigit[]                          = { COMP( X, 1,25,MAN,csumalpha,gcppos1,hasnondigit ), SPEC_END };
static const struct aiComponent spec_X1_28[]                                                        = { COMP( X, 1,28,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_X1_30[]                                                        = { COMP( X, 1,30,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_X1_30_gcppos1[]                                                = { COMP( X, 1,30,MAN,gcppos1,_,_ ),                   SPEC_END };
static const struct aiComponent spec_X1_34_iban[]                                                   = { COMP( X, 1,34,MAN,iban,_,_ ),                      SPEC_END };
static const struct aiComponent spec_X1_35_pcenc[]                                                  = { COMP( X, 1,35,MAN,pcenc,_,_ ),                     SPEC_END };
static const struct aiComponent spec_X1_40_pcenc[]                                                  = { COMP( X, 1,40,MAN,pcenc,_,_ ),                     SPEC_END };
static const struct aiComponent spec_X1_50[]                                                        = { COMP( X, 1,50,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_X1_70[]                                                        = { COMP( X, 1,70,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_X1_70_couponcode[]                                             = { COMP( X, 1,70,MAN,couponcode,_,_ ),                SPEC_END };
static const struct aiComponent spec_X1_70_couponposoffer[]                                         = { COMP( X, 1,70,MAN,couponposoffer,_,_ ),            SPEC_END };
static const struct aiComponent spec_X1_70_pcenc[]                                                  = { COMP( X, 1,70,MAN,pcenc,_,_ ),                     SPEC_END };
static const struct aiComponent spec_X1_90[]                                                        = { COMP( X, 1,90,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_X1_90_pcenc[]                                                  = { COMP( X, 1,90,MAN,pcenc,_,_ ),                     SPEC_END };
static const struct aiComponent spec_X2__X1_28[]                                                    = { COMP( X, 2, 2,MAN,_,_,_ ),                         COMP( X, 1,28,MAN,_,_,_ ),                         SPEC_END };
static const struct aiComponent spec_X2_iso3166alpha2[]                                             = { COMP( X, 2, 2,MAN,iso3166alpha2,_,_ ),             SPEC_END };
static const struct aiComponent spec_X3_posinseqslash[]                                             = { COMP( X, 3, 3,MAN,posinseqslash,_,_ ),             SPEC_END };
static const struct aiComponent spec_Y1_30_gcppos1[]                                                = { COMP( Y, 1,30,MAN,gcppos1,_,_ ),                   SPEC_END };
static const struct aiComponent spec_Z1_90[]                                                        = { COMP( Z, 1,90,MAN,_,_,_ ),                         SPEC_END };

static const struct aiEntry embedded_ai_table[] = {
	AI_ENTRY( "00"  , '0', NO_FNC1, DL_DATA_ATTR, spec_N18_csum_gcppos2,                                               "dlpkey",                                                     "SSCC"                      ),
	AI_ENTRY( "01"  , '1', NO_FNC1, DL_DATA_ATTR, spec_N14_csum_gcppos2,                                               "ex=255,37 dlpkey=22,10,21|235",                              "GTIN"                      ),
	AI_ENTRY( "02"  , '2', NO_FNC1, DL_DATA_ATTR, spec_N14_csum_gcppos2,                                               "ex=01,03 req=37",                                            "CONTENT"                   ),
	AI_ENTRY( "03"  , '3', NO_FNC1, NO_DATA_ATTR, spec_N14_csum_gcppos2,                                               "ex=01,02,37,235",                                            "MTO GTIN"                  ),
	AI_ENTRY( "10"  , '0', DO_FNC1, DL_DATA_ATTR, spec_X1_20,                                                          "req=01,02,03,8006,8026",                                     "BATCH/LOT"                 ),
	AI_ENTRY( "11"  , '1', NO_FNC1, DL_DATA_ATTR, spec_N6_yymmd0,                                                      "req=01,02,03,8006,8026",                                     "PROD DATE"                 ),
	AI_ENTRY( "12"  , '2', NO_FNC1, DL_DATA_ATTR, spec_N6_yymmd0,                                                      "req=8020",                                                   "DUE DATE"                  ),
	AI_ENTRY( "13"  , '3', NO_FNC1, DL_DATA_ATTR, spec_N6_yymmd0,                                                      "req=01,02,03,8006,8026",                                     "PACK DATE"                 ),
	AI_ENTRY( "15"  , '5', NO_FNC1, DL_DATA_ATTR, spec_N6_yymmd0,                                                      "req=01,02,03,8006,8026",                                     "BEST BEFORE or BEST BY"    ),
	AI_ENTRY( "16"  , '6', NO_FNC1, DL_DATA_ATTR, spec_N6_yymmd0,                                                      "req=01,02,03,8006,8026",                                     "SELL BY"                   ),
	AI_ENTRY( "17"  , '7', NO_FNC1, DL_DATA_ATTR, spec_N6_yymmd0,                                                      "req=01,02,03,255,8006,8026",                                 "USE BY or EXPIRY"          ),
	AI_ENTRY( "20"  , '0', NO_FNC1, DL_DATA_ATTR, spec_N2,                                                             "req=01,02,03,8006,8026",                                     "IVN"                       ),
	AI_ENTRY( "21"  , '1', DO_FNC1, NO_DATA_ATTR, spec_X1_20,                                                          "req=01,03,8006 ex=235",                                      "SERIAL"                    ),
	AI_ENTRY( "22"  , '2', DO_FNC1, NO_DATA_ATTR, spec_X1_20,                                                          "req=01,8006",                                                "PVN"                       ),
	AI_ENTRY( "235" , '5', DO_FNC1, NO_DATA_ATTR, spec_X1_28,                                                          "req=01",                                                     "TPX"                       ),
	AI_ENTRY( "240" , '0', DO_FNC1, DL_DATA_ATTR, spec_X1_30,                                                          "req=01,02,03,8006,8026",                                     "ADDITIONAL ID"             ),
	AI_ENTRY( "241" , '1', DO_FNC1, DL_DATA_ATTR, spec_X1_30,                                                          "req=01,02,03,8006,8026",                                     "CUST. PART No."            ),
	AI_ENTRY( "242" , '2', DO_FNC1, DL_DATA_ATTR, spec_N1_6,                                                           "req=01,02,8006,8026",                                        "MTO VARIANT"               ),
	AI_ENTRY( "243" , '3', DO_FNC1, DL_DATA_ATTR, spec_X1_20,                                                          "req=01,03",                                                  "PCN"                       ),
	AI_ENTRY( "250" , '0', DO_FNC1, DL_DATA_ATTR, spec_X1_30,                                                          "req=01+21,03+21,8006+21",                                    "SECONDARY SERIAL"          ),
	AI_ENTRY( "251" , '1', DO_FNC1, DL_DATA_ATTR, spec_X1_30,                                                          "req=01,03,8006",                                             "REF. TO SOURCE"            ),
	AI_ENTRY( "253" , '3', DO_FNC1, DL_DATA_ATTR, spec_N13_csum_gcppos1__X1_17o,                                       "dlpkey",                                                     "GDTI"                      ),
	AI_ENTRY( "254" , '4', DO_FNC1, NO_DATA_ATTR, spec_X1_20,                                                          "req=414",                                                    "GLN EXTENSION COMPONENT"   ),
	AI_ENTRY( "255" , '5', DO_FNC1, DL_DATA_ATTR, spec_N13_csum_gcppos1__N1_12o,                                       "dlpkey ex=01,02,415,8006,8020,8026",                         "GCN"                       ),
	AI_ENTRY( "30"  , '0', DO_FNC1, DL_DATA_ATTR, spec_N1_8,                                                           "req=01,02",                                                  "VAR. COUNT"                ),
	AI_ENTRY( "3100", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=310n",                                          "NET WEIGHT (kg)"           ),
	AI_ENTRY( "3110", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=311n",                                          "LENGTH (m)"                ),
	AI_ENTRY( "3120", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=312n",                                          "WIDTH (m)"                 ),
	AI_ENTRY( "3130", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=313n",                                          "HEIGHT (m)"                ),
	AI_ENTRY( "3140", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=314n",                                          "AREA (m^2)"                ),
	AI_ENTRY( "3150", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=315n",                                          "NET VOLUME (l)"            ),
	AI_ENTRY( "3160", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=316n",                                          "NET VOLUME (m^3)"          ),
	AI_ENTRY( "3200", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=320n",                                          "NET WEIGHT (lb)"           ),
	AI_ENTRY( "3210", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=321n",                                          "LENGTH (in)"               ),
	AI_ENTRY( "3220", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=322n",                                          "LENGTH (ft)"               ),
	AI_ENTRY( "3230", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=323n",                                          "LENGTH (yd)"               ),
	AI_ENTRY( "3240", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=324n",                                          "WIDTH (in)"                ),
	AI_ENTRY( "3250", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=325n",                                          "WIDTH (ft)"                ),
	AI_ENTRY( "3260", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=326n",                                          "WIDTH (yd)"                ),
	AI_ENTRY( "3270", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=327n",                                          "HEIGHT (in)"               ),
	AI_ENTRY( "3280", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=328n",                                          "HEIGHT (ft)"               ),
	AI_ENTRY( "3290", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=329n",                                          "HEIGHT (yd)"               ),
	AI_ENTRY( "3300", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=330n",                                          "GROSS WEIGHT (kg)"         ),
	AI_ENTRY( "3310", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=331n",                                          "LENGTH (m), log"           ),
	AI_ENTRY( "3320", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=332n",                                          "WIDTH (m), log"            ),
	AI_ENTRY( "3330", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=333n",                                          "HEIGHT (m), log"           ),
	AI_ENTRY( "3340", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=334n",                                          "AREA (m^2), log"           ),
	AI_ENTRY( "3350", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=335n",                                          "VOLUME (l), log"           ),
	AI_ENTRY( "3360", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=336n",                                          "VOLUME (m^3), log"         ),
	AI_ENTRY( "3370", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01 ex=337n",                                             "KG PER m^2"                ),
	AI_ENTRY( "3400", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=340n",                                          "GROSS WEIGHT (lb)"         ),
	AI_ENTRY( "3410", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=341n",                                          "LENGTH (in), log"          ),
	AI_ENTRY( "3420", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=342n",                                          "LENGTH (ft), log"          ),
	AI_ENTRY( "3430", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=343n",                                          "LENGTH (yd), log"          ),
	AI_ENTRY( "3440", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=344n",                                          "WIDTH (in), log"           ),
	AI_ENTRY( "3450", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=345n",                                          "WIDTH (ft), log"           ),
	AI_ENTRY( "3460", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=346n",                                          "WIDTH (yd), log"           ),
	AI_ENTRY( "3470", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=347n",                                          "HEIGHT (in), log"          ),
	AI_ENTRY( "3480", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=348n",                                          "HEIGHT (ft), log"          ),
	AI_ENTRY( "3490", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=349n",                                          "HEIGHT (yd), log"          ),
	AI_ENTRY( "3500", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=350n",                                          "AREA (in^2)"               ),
	AI_ENTRY( "3510", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=351n",                                          "AREA (ft^2)"               ),
	AI_ENTRY( "3520", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=352n",                                          "AREA (yd^2)"               ),
	AI_ENTRY( "3530", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=353n",                                          "AREA (in^2), log"          ),
	AI_ENTRY( "3540", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=354n",                                          "AREA (ft^2), log"          ),
	AI_ENTRY( "3550", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=355n",                                          "AREA (yd^2), log"          ),
	AI_ENTRY( "3560", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=356n",                                          "NET WEIGHT (tr oz)"        ),
	AI_ENTRY( "3570", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=357n",                                          "NET VOLUME (oz)"           ),
	AI_ENTRY( "3600", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=360n",                                          "NET VOLUME (qt (US))"      ),
	AI_ENTRY( "3610", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=361n",                                          "NET VOLUME (gal.)"         ),
	AI_ENTRY( "3620", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=362n",                                          "VOLUME (qt (US)), log"     ),
	AI_ENTRY( "3630", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=363n",                                          "VOLUME (gal (US)), log"    ),
	AI_ENTRY( "3640", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=364n",                                          "NET VOLUME (in^3)"         ),
	AI_ENTRY( "3650", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=365n",                                          "NET VOLUME (ft^3)"         ),
	AI_ENTRY( "3660", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02 ex=366n",                                          "NET VOLUME (yd^3)"         ),
	AI_ENTRY( "3670", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=367n",                                          "VOLUME (in^3), log"        ),
	AI_ENTRY( "3680", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=368n",                                          "VOLUME (ft^3), log"        ),
	AI_ENTRY( "3690", '5', NO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=00,01 ex=369n",                                          "VOLUME (yd^3), log"        ),
	AI_ENTRY( "37"  , '7', DO_FNC1, DL_DATA_ATTR, spec_N1_8,                                                           "req=00+02,00+8026",                                          "COUNT"                     ),
	AI_ENTRY( "3900", '9', DO_FNC1, DL_DATA_ATTR, spec_N1_15,                                                          "req=255,8020 ex=390n,391n,394n,8111",                        "AMOUNT"                    ),
	AI_ENTRY( "3910", '9', DO_FNC1, DL_DATA_ATTR, spec_N3_iso4217__N1_15,                                              "req=8020 ex=391n",                                           "AMOUNT"                    ),
	AI_ENTRY( "3920", '9', DO_FNC1, DL_DATA_ATTR, spec_N1_15,                                                          "req=01+30,01+31nn,01+32nn,01+35nn,01+36nn ex=392n,393n",     "PRICE"                     ),
	AI_ENTRY( "3930", '9', DO_FNC1, DL_DATA_ATTR, spec_N3_iso4217__N1_15,                                              "req=30,31nn,32nn,35nn,36nn ex=393n",                         "PRICE"                     ),
	AI_ENTRY( "3940", '3', DO_FNC1, DL_DATA_ATTR, spec_N4,                                                             "req=255 ex=394n,8111",                                       "PRCNT OFF"                 ),
	AI_ENTRY( "3950", '5', DO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=30,31nn,32nn,35nn,36nn ex=392n,393n,395n,8005",          "PRICE/UoM"                 ),
	AI_ENTRY( "400" , '0', DO_FNC1, DL_DATA_ATTR, spec_X1_30,                                                          "",                                                           "ORDER NUMBER"              ),
	AI_ENTRY( "401" , '1', DO_FNC1, DL_DATA_ATTR, spec_X1_30_gcppos1,                                                  "dlpkey",                                                     "GINC"                      ),
	AI_ENTRY( "402" , '2', DO_FNC1, DL_DATA_ATTR, spec_N17_csum_gcppos1,                                               "dlpkey",                                                     "GSIN"                      ),
	AI_ENTRY( "403" , '3', DO_FNC1, DL_DATA_ATTR, spec_X1_30,                                                          "req=00",                                                     "ROUTE"                     ),
	AI_ENTRY( "410" , '0', NO_FNC1, DL_DATA_ATTR, spec_N13_csum_gcppos1,                                               "",                                                           "SHIP TO LOC"               ),
	AI_ENTRY( "411" , '1', NO_FNC1, DL_DATA_ATTR, spec_N13_csum_gcppos1,                                               "",                                                           "BILL TO"                   ),
	AI_ENTRY( "412" , '2', NO_FNC1, DL_DATA_ATTR, spec_N13_csum_gcppos1,                                               "",                                                           "PURCHASE FROM"             ),
	AI_ENTRY( "413" , '3', NO_FNC1, DL_DATA_ATTR, spec_N13_csum_gcppos1,                                               "",                                                           "SHIP FOR LOC"              ),
	AI_ENTRY( "414" , '4', NO_FNC1, DL_DATA_ATTR, spec_N13_csum_gcppos1,                                               "dlpkey=254|7040",                                            "LOC No."                   ),
	AI_ENTRY( "415" , '5', NO_FNC1, DL_DATA_ATTR, spec_N13_csum_gcppos1,                                               "req=8020 dlpkey=8020",                                       "PAY TO"                    ),
	AI_ENTRY( "416" , '6', NO_FNC1, DL_DATA_ATTR, spec_N13_csum_gcppos1,                                               "",                                                           "PROD/SERV LOC"             ),
	AI_ENTRY( "417" , '7', NO_FNC1, DL_DATA_ATTR, spec_N13_csum_gcppos1,                                               "dlpkey=7040",                                                "PARTY"                     ),
	AI_ENTRY( "420" , '0', DO_FNC1, DL_DATA_ATTR, spec_X1_20,                                                          "ex=421",                                                     "SHIP TO POST"              ),
	AI_ENTRY( "421" , '1', DO_FNC1, DL_DATA_ATTR, spec_N3_iso3166__X1_9,                                               "ex=4307",                                                    "SHIP TO POST"              ),
	AI_ENTRY( "422" , '2', DO_FNC1, DL_DATA_ATTR, spec_N3_iso3166,                                                     "req=01,02,03,8006,8026 ex=426",                              "ORIGIN"                    ),
	AI_ENTRY( "423" , '3', DO_FNC1, DL_DATA_ATTR, spec_N3_iso3166__N3o_iso3166__N3o_iso3166__N3o_iso3166__N3o_iso3166, "req=01,02,03 ex=426",                                        "COUNTRY - INITIAL PROCESS" ),
	AI_ENTRY( "424" , '4', DO_FNC1, DL_DATA_ATTR, spec_N3_iso3166,                                                     "req=01,02,03 ex=426",                                        "COUNTRY - PROCESS"         ),
	AI_ENTRY( "425" , '5', DO_FNC1, DL_DATA_ATTR, spec_N3_iso3166__N3o_iso3166__N3o_iso3166__N3o_iso3166__N3o_iso3166, "req=01,02,03 ex=426",                                        "COUNTRY - DISASSEMBLY"     ),
	AI_ENTRY( "426" , '6', DO_FNC1, DL_DATA_ATTR, spec_N3_iso3166,                                                     "req=01,02,03",                                               "COUNTRY - FULL PROCESS"    ),
	AI_ENTRY( "427" , '7', DO_FNC1, DL_DATA_ATTR, spec_X1_3,                                                           "req=01+422,02+422,03+422",                                   "ORIGIN SUBDIVISION"        ),
	AI_ENTRY( "4300", '0', DO_FNC1, DL_DATA_ATTR, spec_X1_35_pcenc,                                                    "req=00",                                                     "SHIP TO COMP"              ),
	AI_ENTRY( "4301", '1', DO_FNC1, DL_DATA_ATTR, spec_X1_35_pcenc,                                                    "req=00",                                                     "SHIP TO NAME"              ),
	AI_ENTRY( "4302", '2', DO_FNC1, DL_DATA_ATTR, spec_X1_70_pcenc,                                                    "req=00",                                                     "SHIP TO ADD1"              ),
	AI_ENTRY( "4303", '3', DO_FNC1, DL_DATA_ATTR, spec_X1_70_pcenc,                                                    "req=4302",                                                   "SHIP TO ADD2"              ),
	AI_ENTRY( "4304", '4', DO_FNC1, DL_DATA_ATTR, spec_X1_70_pcenc,                                                    "req=00",                                                     "SHIP TO SUB"               ),
	AI_ENTRY( "4305", '5', DO_FNC1, DL_DATA_ATTR, spec_X1_70_pcenc,                                                    "req=00",                                                     "SHIP TO LOC"               ),
	AI_ENTRY( "4306", '6', DO_FNC1, DL_DATA_ATTR, spec_X1_70_pcenc,                                                    "req=00",                                                     "SHIP TO REG"               ),
	AI_ENTRY( "4307", '7', DO_FNC1, DL_DATA_ATTR, spec_X2_iso3166alpha2,                                               "req=00",                                                     "SHIP TO COUNTRY"           ),
	AI_ENTRY( "4308", '8', DO_FNC1, DL_DATA_ATTR, spec_X1_30,                                                          "req=00",                                                     "SHIP TO PHONE"             ),
	AI_ENTRY( "4309", '9', DO_FNC1, DL_DATA_ATTR, spec_N10_latitude__N10_longitude,                                    "req=00",                                                     "SHIP TO GEO"               ),
	AI_ENTRY( "4310", '0', DO_FNC1, DL_DATA_ATTR, spec_X1_35_pcenc,                                                    "req=00",                                                     "RTN TO COMP"               ),
	AI_ENTRY( "4311", '1', DO_FNC1, DL_DATA_ATTR, spec_X1_35_pcenc,                                                    "req=00",                                                     "RTN TO NAME"               ),
	AI_ENTRY( "4312", '2', DO_FNC1, DL_DATA_ATTR, spec_X1_70_pcenc,                                                    "req=00",                                                     "RTN TO ADD1"               ),
	AI_ENTRY( "4313", '3', DO_FNC1, DL_DATA_ATTR, spec_X1_70_pcenc,                                                    "req=4312",                                                   "RTN TO ADD2"               ),
	AI_ENTRY( "4314", '4', DO_FNC1, DL_DATA_ATTR, spec_X1_70_pcenc,                                                    "req=00",                                                     "RTN TO SUB"                ),
	AI_ENTRY( "4315", '5', DO_FNC1, DL_DATA_ATTR, spec_X1_70_pcenc,                                                    "req=00",                                                     "RTN TO LOC"                ),
	AI_ENTRY( "4316", '6', DO_FNC1, DL_DATA_ATTR, spec_X1_70_pcenc,                                                    "req=00",                                                     "RTN TO REG"                ),
	AI_ENTRY( "4317", '7', DO_FNC1, DL_DATA_ATTR, spec_X2_iso3166alpha2,                                               "req=00",                                                     "RTN TO COUNTRY"            ),
	AI_ENTRY( "4318", '8', DO_FNC1, DL_DATA_ATTR, spec_X1_20,                                                          "req=00",                                                     "RTN TO POST"               ),
	AI_ENTRY( "4319", '9', DO_FNC1, DL_DATA_ATTR, spec_X1_30,                                                          "req=00",                                                     "RTN TO PHONE"              ),
	AI_ENTRY( "4320", '0', DO_FNC1, DL_DATA_ATTR, spec_X1_35_pcenc,                                                    "req=00",                                                     "SRV DESCRIPTION"           ),
	AI_ENTRY( "4321", '1', DO_FNC1, DL_DATA_ATTR, spec_N1_yesno,                                                       "req=00",                                                     "DANGEROUS GOODS"           ),
	AI_ENTRY( "4322", '2', DO_FNC1, DL_DATA_ATTR, spec_N1_yesno,                                                       "req=00",                                                     "AUTH TO LEAVE"             ),
	AI_ENTRY( "4323", '3', DO_FNC1, DL_DATA_ATTR, spec_N1_yesno,                                                       "req=00",                                                     "SIG REQUIRED"              ),
	AI_ENTRY( "4324", '4', DO_FNC1, DL_DATA_ATTR, spec_N6_yymmd0__N4_hhmi,                                             "req=00",                                                     "NOT BEF DEL DT"            ),
	AI_ENTRY( "4325", '5', DO_FNC1, DL_DATA_ATTR, spec_N6_yymmd0__N4_hhmi,                                             "req=00",                                                     "NOT AFT DEL DT"            ),
	AI_ENTRY( "4326", '6', DO_FNC1, DL_DATA_ATTR, spec_N6_yymmdd,                                                      "req=00",                                                     "REL DATE"                  ),
	AI_ENTRY( "4330", '0', DO_FNC1, DL_DATA_ATTR, spec_N6__X1o_hyphen,                                                 "req=00 ex=4331",                                             "MAX TEMP F."               ),
	AI_ENTRY( "4331", '1', DO_FNC1, DL_DATA_ATTR, spec_N6__X1o_hyphen,                                                 "req=00 ex=4330",                                             "MAX TEMP C."               ),
	AI_ENTRY( "4332", '2', DO_FNC1, DL_DATA_ATTR, spec_N6__X1o_hyphen,                                                 "req=00 ex=4333",                                             "MIN TEMP F."               ),
	AI_ENTRY( "4333", '3', DO_FNC1, DL_DATA_ATTR, spec_N6__X1o_hyphen,                                                 "req=00 ex=4332",                                             "MIN TEMP C."               ),
	AI_ENTRY( "7001", '1', DO_FNC1, DL_DATA_ATTR, spec_N13,                                                            "req=01,02,8006,8026",                                        "NSN"                       ),
	AI_ENTRY( "7002", '2', DO_FNC1, DL_DATA_ATTR, spec_X1_30,                                                          "req=01,02",                                                  "MEAT CUT"                  ),
	AI_ENTRY( "7003", '3', DO_FNC1, DL_DATA_ATTR, spec_N6_yymmdd__N4_hhmi,                                             "req=01,02,03",                                               "EXPIRY TIME"               ),
	AI_ENTRY( "7004", '4', DO_FNC1, DL_DATA_ATTR, spec_N1_4,                                                           "req=01+10,03+10",                                            "ACTIVE POTENCY"            ),
	AI_ENTRY( "7005", '5', DO_FNC1, DL_DATA_ATTR, spec_X1_12,                                                          "req=01,02",                                                  "CATCH AREA"                ),
	AI_ENTRY( "7006", '6', DO_FNC1, DL_DATA_ATTR, spec_N6_yymmdd,                                                      "req=01,02",                                                  "FIRST FREEZE DATE"         ),
	AI_ENTRY( "7007", '7', DO_FNC1, DL_DATA_ATTR, spec_N6_yymmdd__N6o_yymmdd,                                          "req=01,02",                                                  "HARVEST DATE"              ),
	AI_ENTRY( "7008", '8', DO_FNC1, DL_DATA_ATTR, spec_X1_3,                                                           "req=01,02",                                                  "AQUATIC SPECIES"           ),
	AI_ENTRY( "7009", '9', DO_FNC1, DL_DATA_ATTR, spec_X1_10,                                                          "req=01,02",                                                  "FISHING GEAR TYPE"         ),
	AI_ENTRY( "7010", '0', DO_FNC1, DL_DATA_ATTR, spec_X1_2,                                                           "req=01,02,03",                                               "PROD METHOD"               ),
	AI_ENTRY( "7011", '1', DO_FNC1, DL_DATA_ATTR, spec_N6_yymmdd__N4o_hhmi,                                            "req=01,02,03",                                               "TEST BY DATE"              ),
	AI_ENTRY( "7020", '0', DO_FNC1, DL_DATA_ATTR, spec_X1_20,                                                          "req=01+416,03+416,8006+416",                                 "REFURB LOT"                ),
	AI_ENTRY( "7021", '1', DO_FNC1, DL_DATA_ATTR, spec_X1_20,                                                          "req=01,03,8006",                                             "FUNC STAT"                 ),
	AI_ENTRY( "7022", '2', DO_FNC1, DL_DATA_ATTR, spec_X1_20,                                                          "req=01+7021,03+7021,8006+7021",                              "REV STAT"                  ),
	AI_ENTRY( "7023", '3', DO_FNC1, DL_DATA_ATTR, spec_X1_30_gcppos1,                                                  "",                                                           "GIAI - ASSEMBLY"           ),
	AI_ENTRY( "7030", '0', DO_FNC1, DL_DATA_ATTR, spec_N3_iso3166999__X1_27,                                           "req=01,02",                                                  "PROCESSOR # 0"             ),
	AI_ENTRY( "7031", '1', DO_FNC1, DL_DATA_ATTR, spec_N3_iso3166999__X1_27,                                           "req=01,02",                                                  "PROCESSOR # 1"             ),
	AI_ENTRY( "7032", '2', DO_FNC1, DL_DATA_ATTR, spec_N3_iso3166999__X1_27,                                           "req=01,02",                                                  "PROCESSOR # 2"             ),
	AI_ENTRY( "7033", '3', DO_FNC1, DL_DATA_ATTR, spec_N3_iso3166999__X1_27,                                           "req=01,02",                                                  "PROCESSOR # 3"             ),
	AI_ENTRY( "7034", '4', DO_FNC1, DL_DATA_ATTR, spec_N3_iso3166999__X1_27,                                           "req=01,02",                                                  "PROCESSOR # 4"             ),
	AI_ENTRY( "7035", '5', DO_FNC1, DL_DATA_ATTR, spec_N3_iso3166999__X1_27,                                           "req=01,02",                                                  "PROCESSOR # 5"             ),
	AI_ENTRY( "7036", '6', DO_FNC1, DL_DATA_ATTR, spec_N3_iso3166999__X1_27,                                           "req=01,02",                                                  "PROCESSOR # 6"             ),
	AI_ENTRY( "7037", '7', DO_FNC1, DL_DATA_ATTR, spec_N3_iso3166999__X1_27,                                           "req=01,02",                                                  "PROCESSOR # 7"             ),
	AI_ENTRY( "7038", '8', DO_FNC1, DL_DATA_ATTR, spec_N3_iso3166999__X1_27,                                           "req=01,02",                                                  "PROCESSOR # 8"             ),
	AI_ENTRY( "7039", '9', DO_FNC1, DL_DATA_ATTR, spec_N3_iso3166999__X1_27,                                           "req=01,02",                                                  "PROCESSOR # 9"             ),
	AI_ENTRY( "7040", '0', DO_FNC1, NO_DATA_ATTR, spec_N1__X1__X1__X1_importeridx,                                     "",                                                           "UIC+EXT"                   ),
	AI_ENTRY( "7041", '1', DO_FNC1, NO_DATA_ATTR, spec_X1_4_packagetype,                                               "req=00",                                                     "UFRGT UNIT TYPE"           ),
	AI_ENTRY( "710" , '0', DO_FNC1, DL_DATA_ATTR, spec_X1_20,                                                          "req=01",                                                     "NHRN PZN"                  ),
	AI_ENTRY( "711" , '1', DO_FNC1, DL_DATA_ATTR, spec_X1_20,                                                          "req=01",                                                     "NHRN CIP"                  ),
	AI_ENTRY( "712" , '2', DO_FNC1, DL_DATA_ATTR, spec_X1_20,                                                          "req=01",                                                     "NHRN CN"                   ),
	AI_ENTRY( "713" , '3', DO_FNC1, DL_DATA_ATTR, spec_X1_20,                                                          "req=01",                                                     "NHRN DRN"                  ),
	AI_ENTRY( "714" , '4', DO_FNC1, DL_DATA_ATTR, spec_X1_20,                                                          "req=01",                                                     "NHRN AIM"                  ),
	AI_ENTRY( "715" , '5', DO_FNC1, DL_DATA_ATTR, spec_X1_20,                                                          "req=01",                                                     "NHRN NDC"                  ),
	AI_ENTRY( "716" , '6', DO_FNC1, DL_DATA_ATTR, spec_X1_20,                                                          "req=01",                                                     "NHRN AIC"                  ),
	AI_ENTRY( "717" , '7', DO_FNC1, DL_DATA_ATTR, spec_X1_20,                                                          "req=01",                                                     "NHRN SRN"                  ),
	AI_ENTRY( "7230", '0', DO_FNC1, DL_DATA_ATTR, spec_X2__X1_28,                                                      "req=01,8004",                                                "CERT # 1"                  ),
	AI_ENTRY( "7231", '1', DO_FNC1, DL_DATA_ATTR, spec_X2__X1_28,                                                      "req=01,8004",                                                "CERT # 2"                  ),
	AI_ENTRY( "7232", '2', DO_FNC1, DL_DATA_ATTR, spec_X2__X1_28,                                                      "req=01,8004",                                                "CERT # 3"                  ),
	AI_ENTRY( "7233", '3', DO_FNC1, DL_DATA_ATTR, spec_X2__X1_28,                                                      "req=01,8004",                                                "CERT # 4"                  ),
	AI_ENTRY( "7234", '4', DO_FNC1, DL_DATA_ATTR, spec_X2__X1_28,                                                      "req=01,8004",                                                "CERT # 5"                  ),
	AI_ENTRY( "7235", '5', DO_FNC1, DL_DATA_ATTR, spec_X2__X1_28,                                                      "req=01,8004",                                                "CERT # 6"                  ),
	AI_ENTRY( "7236", '6', DO_FNC1, DL_DATA_ATTR, spec_X2__X1_28,                                                      "req=01,8004",                                                "CERT # 7"                  ),
	AI_ENTRY( "7237", '7', DO_FNC1, DL_DATA_ATTR, spec_X2__X1_28,                                                      "req=01,8004",                                                "CERT # 8"                  ),
	AI_ENTRY( "7238", '8', DO_FNC1, DL_DATA_ATTR, spec_X2__X1_28,                                                      "req=01,8004",                                                "CERT # 9"                  ),
	AI_ENTRY( "7239", '9', DO_FNC1, DL_DATA_ATTR, spec_X2__X1_28,                                                      "req=01,8004",                                                "CERT # 10"                 ),
	AI_ENTRY( "7240", '0', DO_FNC1, DL_DATA_ATTR, spec_X1_20,                                                          "req=01,8006 ex=03",                                          "PROTOCOL"                  ),
	AI_ENTRY( "7241", '1', DO_FNC1, DL_DATA_ATTR, spec_N2_mediatype,                                                   "req=8017,8018",                                              "AIDC MEDIA TYPE"           ),
	AI_ENTRY( "7242", '2', DO_FNC1, DL_DATA_ATTR, spec_X1_25,                                                          "req=8017,8018",                                              "VCN"                       ),
	AI_ENTRY( "7250", '0', DO_FNC1, DL_DATA_ATTR, spec_N8_yyyymmdd,                                                    "req=8018 ex=7251",                                           "DOB"                       ),
	AI_ENTRY( "7251", '1', DO_FNC1, DL_DATA_ATTR, spec_N8_yyyymmdd__N4_hhmi,                                           "req=8018 ex=7250",                                           "DOB TIME"                  ),
	AI_ENTRY( "7252", '2', DO_FNC1, DL_DATA_ATTR, spec_N1_iso5218,                                                     "req=8018",                                                   "BIO SEX"                   ),
	AI_ENTRY( "7253", '3', DO_FNC1, DL_DATA_ATTR, spec_X1_40_pcenc,                                                    "req=8017,8018 ex=7256,7259",                                 "FAMILY NAME"               ),
	AI_ENTRY( "7254", '4', DO_FNC1, DL_DATA_ATTR, spec_X1_40_pcenc,                                                    "req=8017,8018 ex=7256,7259",                                 "GIVEN NAME"                ),
	AI_ENTRY( "7255", '5', DO_FNC1, DL_DATA_ATTR, spec_X1_10,                                                          "req=8017,8018 ex=7256,7259",                                 "SUFFIX"                    ),
	AI_ENTRY( "7256", '6', DO_FNC1, DL_DATA_ATTR, spec_X1_90_pcenc,                                                    "req=8017,8018",                                              "FULL NAME"                 ),
	AI_ENTRY( "7257", '7', DO_FNC1, DL_DATA_ATTR, spec_X1_70_pcenc,                                                    "req=8018",                                                   "PERSON ADDR"               ),
	AI_ENTRY( "7258", '8', DO_FNC1, DL_DATA_ATTR, spec_X3_posinseqslash,                                               "req=8018+7259",                                              "BIRTH SEQUENCE"            ),
	AI_ENTRY( "7259", '9', DO_FNC1, DL_DATA_ATTR, spec_X1_40_pcenc,                                                    "req=8018 ex=7256",                                           "BABY"                      ),
	AI_ENTRY( "8001", '1', DO_FNC1, DL_DATA_ATTR, spec_N4_nonzero__N5_nonzero__N3_nonzero__N1_winding__N1,             "req=01",                                                     "DIMENSIONS"                ),
	AI_ENTRY( "8002", '2', DO_FNC1, DL_DATA_ATTR, spec_X1_20,                                                          "",                                                           "CMT No."                   ),
	AI_ENTRY( "8003", '3', DO_FNC1, DL_DATA_ATTR, spec_N1_zero__N13_csum_gcppos1__X1_16o,                              "dlpkey",                                                     "GRAI"                      ),
	AI_ENTRY( "8004", '4', DO_FNC1, DL_DATA_ATTR, spec_X1_30_gcppos1,                                                  "dlpkey=7040",                                                "GIAI"                      ),
	AI_ENTRY( "8005", '5', DO_FNC1, DL_DATA_ATTR, spec_N6,                                                             "req=01,02",                                                  "PRICE PER UNIT"            ),
	AI_ENTRY( "8006", '6', DO_FNC1, DL_DATA_ATTR, spec_N14_csum_gcppos2__N4_pieceoftotal,                              "ex=01,03,37 dlpkey=22,10,21",                                "ITIP"                      ),
	AI_ENTRY( "8007", '7', DO_FNC1, DL_DATA_ATTR, spec_X1_34_iban,                                                     "req=415",                                                    "IBAN"                      ),
	AI_ENTRY( "8008", '8', DO_FNC1, DL_DATA_ATTR, spec_N6_yymmdd__N2_hh__N2o_mi__N2o_ss,                               "req=01,02,03",                                               "PROD TIME"                 ),
	AI_ENTRY( "8009", '9', DO_FNC1, DL_DATA_ATTR, spec_X1_50,                                                          "req=00,01,03",                                               "OPTSEN"                    ),
	AI_ENTRY( "8010", '0', DO_FNC1, DL_DATA_ATTR, spec_Y1_30_gcppos1,                                                  "dlpkey=8011",                                                "CPID"                      ),
	AI_ENTRY( "8011", '1', DO_FNC1, NO_DATA_ATTR, spec_N1_12_nozeroprefix,                                             "req=8010",                                                   "CPID SERIAL"               ),
	AI_ENTRY( "8012", '2', DO_FNC1, DL_DATA_ATTR, spec_X1_20,                                                          "req=01,03,8006",                                             "VERSION"                   ),
	AI_ENTRY( "8013", '3', DO_FNC1, DL_DATA_ATTR, spec_X1_25_csumalpha_gcppos1,                                        "dlpkey",                                                     "GMN"                       ),
	AI_ENTRY( "8014", '4', DO_FNC1, NO_DATA_ATTR, spec_X1_25_csumalpha_gcppos1_hasnondigit,                            "req=01",                                                     "MUDI"                      ),
	AI_ENTRY( "8017", '7', DO_FNC1, DL_DATA_ATTR, spec_N18_csum_gcppos1,                                               "ex=8018 dlpkey=8019",                                        "GSRN - PROVIDER"           ),
	AI_ENTRY( "8018", '8', DO_FNC1, DL_DATA_ATTR, spec_N18_csum_gcppos1,                                               "ex=8017 dlpkey=8019",                                        "GSRN - RECIPIENT"          ),
	AI_ENTRY( "8019", '9', DO_FNC1, NO_DATA_ATTR, spec_N1_10,                                                          "req=8017,8018",                                              "SRIN"                      ),
	AI_ENTRY( "8020", '0', DO_FNC1, NO_DATA_ATTR, spec_X1_25,                                                          "req=415",                                                    "REF No."                   ),
	AI_ENTRY( "8026", '6', DO_FNC1, DL_DATA_ATTR, spec_N14_csum_gcppos2__N4_pieceoftotal,                              "req=37 ex=02,03,8006",                                       "ITIP CONTENT"              ),
	AI_ENTRY( "8030", '0', DO_FNC1, DL_DATA_ATTR, spec_Z1_90,                                                          "req=00,01+21,03+21,253,255,8003,8004,8006+21,8010+8011,8017,8018","DIGSIG"                    ),
	AI_ENTRY( "8040", '0', DO_FNC1, DL_DATA_ATTR, spec_N15,                                                            "req=01+21",                                                  "IMEI"                      ),
	AI_ENTRY( "8041", '1', DO_FNC1, DL_DATA_ATTR, spec_N15,                                                            "req=01+21+8040",                                             "IMEI2"                     ),
	AI_ENTRY( "8042", '2', DO_FNC1, DL_DATA_ATTR, spec_N32,                                                            "req=01+21+8040",                                             "ESIM"                      ),
	AI_ENTRY( "8043", '3', DO_FNC1, DL_DATA_ATTR, spec_N18__N1_2o,                                                     "req=01+21+8040",                                             "PSIM"                      ),
	AI_ENTRY( "8110", '0', DO_FNC1, DL_DATA_ATTR, spec_X1_70_couponcode,                                               "",                                                           ""                          ),
	AI_ENTRY( "8111", '1', DO_FNC1, DL_DATA_ATTR, spec_N4,                                                             "req=255",                                                    "POINTS"                    ),
	AI_ENTRY( "8112", '2', DO_FNC1, DL_DATA_ATTR, spec_X1_70_couponposoffer,                                           "",                                                           ""                          ),
	AI_ENTRY( "8200", '0', DO_FNC1, NO_DATA_ATTR, spec_X1_70,                                                          "req=01",                                                     "PRODUCT URL"               ),
	AI_ENTRY( "90"  , '0', DO_FNC1, DL_DATA_ATTR, spec_X1_30,                                                          "",                                                           "INTERNAL"                  ),
	AI_ENTRY( "91"  , '9', DO_FNC1, DL_DATA_ATTR, spec_X1_90,                                                          "",                                                           "INTERNAL"                  ),
	AI_ENTRY_TERMINATOR
};

static const char *const embedded_dl_key_qualifiers[] = {
	"00",
	"01",
	"01",
	"01 10",
	"01 10 21",
	"01 21",
	"01 22",
	"01 22 10",
	"01 22 10 21",
	"01 22 21",
	"01 235",
	"253",
	"255",
	"401",
	"402",
	"414",
	"414",
	"414 254",
	"414 7040",
	"415",
	"415 8020",
	"417",
	"417 7040",
	"8003",
	"8004",
	"8004 7040",
	"8006",
	"8006 10",
	"8006 10 21",
	"8006 21",
	"8006 22",
	"8006 22 10",
	"8006 22 10 21",
	"8006 22 21",
	"8010",
	"8010 8011",
	"8013",
	"8017",
	"8017 8019",
	"8018",
	"8018 8019",
};
