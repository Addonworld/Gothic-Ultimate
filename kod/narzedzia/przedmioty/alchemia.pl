# Sklada alchemia.d (cp1250) z tabeli skladnikow na dole.  perl alchemia.pl > alchemia.d
# Nowe skladniki dopisuj tylko na koncu tabeli: numery miejsc sa w zapisach gry (AL_Pk_Sn).
use strict; use warnings; use utf8; binmode STDOUT,':raw:encoding(cp1250)'; my $SLOTS=40;
# typ: r=odnawia, t=czasowy, p=trwaly. grupa: 1 rosliny, 2 zwierzeta, 3 mineraly, 4 mikstury
my @X=qw(HP MP HPM MPM STR DEX PW PF PM SPD); my %L=(HP=>'PT',MP=>'many',HPM=>'maks. PT',MPM=>'maks. many',STR=>'siły',DEX=>'zręczności',PW=>'ochrony przed bronią',PF=>'ochrony przed ogniem',PM=>'ochrony przed magią');
my @I; while(<DATA>){ chomp; next unless /\S/; my($g,$it,$t,$dur,$n,@e)=split /\s*\|\s*/; my %e=map{split /=/}split ' ',$e[0]; push @I,{g=>$g,it=>$it,t=>$t,dur=>$dur,n=>$n,e=>\%e} }
sub eff{ my $i=shift; my @o=map{ $_ eq 'SPD'?'szybkość':sprintf('%+d %s',$i->{e}{$_},$L{$_}) } grep{$i->{e}{$_}}@X; join(', ',@o).($i->{t} eq 't'?', czasowo':$i->{t} eq 'p'?', na stałe':'') }
my @F=(@X,qw(TEMP DUR VAL)); my @R=map{("S$_","C$_")}1..5;
print "// ALCHEMIA wedlug Two Worlds dla Gothic Ultimate (obie czesci). Plik wygenerowany przez generuj.pl\n";
print "var int AL_ON;\nvar int AL_KAT;\nvar int AL_LAST;\n"; print "var int AL_$_;\n" for @R; print "var int AL_I_$_;\n" for @X,qw(T G DUR ITEM); print "var int AL_$_;\n" for @F,qw(N ORG MIN POT ST SP NT NP LVL F OK FOUND NL PER EFFN); print "var int AL_B_$_;\n" for qw(HPM MPM STR DEX PW PF PM T); print "var string AL_NAME;\nvar string AL_EFF;\nvar string AL_TITLE;\nvar string AL_VIS;\n"; print "var string AL_L$_;\n" for 0..4;
for my $k(1..$SLOTS){ print "var int AL_P${k}_$_;\n" for 'USED',@F,@R }
print "func void AL_LOADING(var int id) {\n"; print "  AL_I_$_ = 0;\n" for @X,qw(T G DUR ITEM); print "  AL_NAME = \"\"; AL_EFF = \"\";\n";
for my $j(1..@I){ my $i=$I[$j-1]; print $j>1?"  else if":"  if"; print " (id == $j) { AL_I_ITEM = $i->{it}; AL_I_G = $i->{g}; AL_I_T = ".({r=>0,t=>1,p=>2}->{$i->{t}})."; AL_I_DUR = $i->{dur}; AL_NAME = \"$i->{n}\"; AL_EFF = \"".eff($i)."\";"; for(grep{$i->{e}{$_}}@X){ my $v=$i->{e}{$_}; print " AL_I_$_ = ".($v<0?'-'.abs($v):$v).";" } print " }\n" } print "  ;\n};\n";
# pula mikstur
for my $k(1..$SLOTS){ print "func void AL_LP$k() { ".join(' ',map{"AL_$_ = AL_P${k}_$_;"}@F)." };\n"; print "func void AL_SP$k() { AL_P${k}_USED = 1; ".join(' ',map{"AL_P${k}_$_ = AL_$_;"}@F,@R)." };\n" }
print <<'D';
func string AL_CAT(var string a, var string b) { return ConcatStrings(a, b); };
func string AL_CATI(var string a, var int b) { return ConcatStrings(a, IntToString(b)); };
func int AL_USED(var int id) {
  if (AL_S1 == id) { return AL_C1; }; if (AL_S2 == id) { return AL_C2; }; if (AL_S3 == id) { return AL_C3; }; if (AL_S4 == id) { return AL_C4; }; if (AL_S5 == id) { return AL_C5; };
  return 0;
};
func void AL_EMPTY() { AL_S1 = 0; AL_S2 = 0; AL_S3 = 0; AL_S4 = 0; AL_S5 = 0; AL_C1 = 0; AL_C2 = 0; AL_C3 = 0; AL_C4 = 0; AL_C5 = 0; AL_LAST = 0; };
func void AL_ACC(var int id, var int c) {
  if (c <= 0) { return; };
  AL_LOADING(id); AL_N = AL_N + c;
  if (AL_I_G == 3) { AL_MIN = AL_MIN + c; } else { AL_ORG = AL_ORG + c; };
  if (AL_I_G == 4) { AL_POT = 1; };
  if (AL_I_T == 1) { AL_ST = AL_ST + 1; AL_NT = AL_NT + c; if (AL_I_DUR > AL_DUR) { AL_DUR = AL_I_DUR; }; };
  if (AL_I_T == 2) { AL_SP = AL_SP + 1; AL_NP = AL_NP + c; };
D
print "  AL_$_ = AL_$_ + AL_I_$_ * c;\n" for @X; print "};\n";
print "func void AL_LEVEL() { AL_LVL = 0;"; print " if (PLAYER_TALENT_ALCHEMY[$_] != 0) { AL_LVL = AL_LVL + 1; };" for 0..14; print " if (AL_LVL > 10) { AL_LVL = 10; }; };\n";
print <<'D';
// III. krok z Two Worlds: wartosc * F/10 * (poziom alchemii + 10)/20, nie mniej niz 1
func int AL_SCALE(var int v) {
  if (v == 0) { return 0; };
  var int r; r = v * AL_F * (AL_LVL + 10) / 200;
  if (r < 1) { return 1; }; return r;
};
func void AL_COMPUTE() {
D
print "  AL_$_ = 0;\n" for @F,qw(N ORG MIN POT ST SP NT NP OK);
print "  AL_ACC(AL_S$_, AL_C$_);\n" for 1..5;
print <<'D';
  AL_LEVEL();
  AL_HP = AL_HP * (AL_N + 20) / 20; AL_MP = AL_MP * (AL_N + 20) / 20;
  if (AL_ST > 0) {
    AL_TEMP = 1; AL_F = (AL_N + AL_ST + AL_SP) / 2 + 6; if (AL_F > 14) { AL_F = 14; };
    var int pc; pc = 100 + 20 * AL_NP; if (pc > 190) { pc = 190; };
    pc = pc - 10 * (AL_NT - 1); if (pc < 10) { pc = 10; };
    AL_DUR = AL_DUR * pc / 100 * (AL_LVL + 10) / 20;
    if (AL_DUR < 5) { AL_DUR = 5; }; if (AL_DUR > 480) { AL_DUR = 480; };
  } else { AL_F = AL_N + AL_SP + 8; if (AL_F > 18) { AL_F = 18; }; };
D
print "  AL_$_ = AL_SCALE(AL_$_);\n" for qw(HPM MPM STR DEX PW PF PM); print "  if (AL_SPD > 0) { AL_SPD = 1; };\n";
print <<'D';
  AL_VAL = 5; if (AL_HP > 0) { AL_VAL = AL_VAL + AL_HP / 3; }; if (AL_MP > 0) { AL_VAL = AL_VAL + AL_MP / 3; };
  if (AL_TEMP == 0) { AL_VAL = AL_VAL + (AL_STR + AL_DEX) * 150 + AL_HPM * 20 + AL_MPM * 100; } else { AL_VAL = AL_VAL + (AL_STR + AL_DEX + AL_PW + AL_PF + AL_PM) * 2 + AL_SPD * 50; };
  if (AL_N >= 2) { AL_OK = 1; };
  if (AL_MIN > AL_ORG && AL_POT == 0) { AL_OK = 2; };
  if (AL_HP == 0 && AL_MP == 0 && AL_HPM + AL_MPM + AL_STR + AL_DEX + AL_PW + AL_PF + AL_PM + AL_SPD == 0) { AL_OK = 0; };
};
func void AL_PUT(var string s) {
  var int l; l = AL_NL / AL_PER; if (AL_PER == 1) { l = l + 1; }; AL_NL = AL_NL + 1;
  if (l == 0) { if (Hlp_StrCmp(AL_L0, "")) { AL_L0 = s; } else { AL_L0 = AL_CAT(AL_CAT(AL_L0, ", "), s); }; }
  else if (l == 1) { if (Hlp_StrCmp(AL_L1, "")) { AL_L1 = s; } else { AL_L1 = AL_CAT(AL_CAT(AL_L1, ", "), s); }; }
  else if (l == 2) { if (Hlp_StrCmp(AL_L2, "")) { AL_L2 = s; } else { AL_L2 = AL_CAT(AL_CAT(AL_L2, ", "), s); }; }
  else { if (Hlp_StrCmp(AL_L3, "")) { AL_L3 = s; } else { AL_L3 = AL_CAT(AL_CAT(AL_L3, ", "), s); }; };
};
func void AL_PUTV(var string s, var int v) {
  if (v > 0) { AL_PUT(AL_CATI(AL_CAT(s, " +"), v)); } else if (v < 0) { AL_PUT(AL_CATI(AL_CAT(s, " "), v)); };
};
// Opis, nazwa i wyglad mikstury z biezacych wartosci
func void AL_DESCRIBE() {
D
print "  AL_L$_ = \"\";" for 0..4; print "\n  AL_NL = 0; AL_EFFN = 0; AL_PER = 1;\n"; print "  if (AL_$_ != 0) { AL_EFFN = AL_EFFN + 1; };\n" for @X; print "  if (AL_EFFN > 3) { AL_PER = 2; };\n";
my %O=(HP=>'Punkty trafień',MP=>'Mana',HPM=>'Maks. punkty trafień',MPM=>'Maks. mana',STR=>'Siła',DEX=>'Zręczność',PW=>'Ochrona przed bronią',PF=>'Ochrona przed ogniem',PM=>'Ochrona przed magią'); print "  AL_PUTV(\"$O{$_}\", AL_$_);\n" for grep{$_ ne 'SPD'}@X;
print <<'D';
  if (AL_SPD > 0) { AL_PUT("Szybkość"); };
  if (AL_TEMP > 0) { AL_L4 = AL_CAT(AL_CATI("Czas działania: ", AL_DUR), " s"); }
  else if (AL_STR + AL_DEX + AL_HPM + AL_MPM > 0) { AL_L4 = "Działa na stałe"; };
  var int m; m = AL_PW; AL_TITLE = "Wywar twardej skóry"; AL_VIS = "ItPo_Perm_Health.3ds";
  if (AL_PF > m) { m = AL_PF; AL_TITLE = "Wywar ognioodporności"; AL_VIS = "ItPo_Perm_STR.3ds"; };
  if (AL_PM > m) { m = AL_PM; AL_TITLE = "Wywar ochrony przed magią"; AL_VIS = "ItPo_Perm_Mana.3ds"; };
  if (AL_MPM > m) { m = AL_MPM; AL_VIS = "ItPo_Perm_Mana.3ds"; if (AL_TEMP > 0) { AL_TITLE = "Wywar skupienia"; } else { AL_TITLE = "Eliksir adepta"; }; };
  if (AL_HPM / 3 > m) { m = AL_HPM / 3; AL_VIS = "ItPo_Perm_Health.3ds"; if (AL_TEMP > 0) { AL_TITLE = "Wywar krzepy"; } else { AL_TITLE = "Eliksir żywotności"; }; };
  if (AL_DEX > m) { m = AL_DEX; AL_VIS = "ItPo_Perm_Dex.3ds"; if (AL_TEMP > 0) { AL_TITLE = "Wywar zręczności"; } else { AL_TITLE = "Eliksir łowcy"; }; };
  if (AL_STR > m) { m = AL_STR; AL_VIS = "ItPo_Perm_STR.3ds"; if (AL_TEMP > 0) { AL_TITLE = "Wywar siły"; } else { AL_TITLE = "Eliksir wojownika"; }; };
  if (m == 0) {
    if (AL_SPD > 0) { AL_TITLE = "Wywar pośpiechu"; AL_VIS = "ItPo_Speed.3ds"; }
    else if (AL_HPM > 0) { AL_TITLE = "Eliksir żywotności"; AL_VIS = "ItPo_Perm_Health.3ds"; }
    else if (AL_HP < 0) { AL_TITLE = "Trująca breja"; AL_VIS = "ItPo_Speed.3ds"; }
    else if (AL_HP > 0 && AL_MP > 0) { AL_TITLE = "Wywar odnowy"; AL_VIS = "ItPo_Health_02.3ds"; }
    else if (AL_MP > 0) { AL_TITLE = "Wywar many"; AL_VIS = "ItPo_Mana_01.3ds"; }
    else { AL_TITLE = "Wywar leczniczy"; AL_VIS = "ItPo_Health_01.3ds"; };
  };
};
// ---- dzialanie mikstury
func void AL_BUFFADD(var int z) {
  hero.attribute[1] = hero.attribute[1] + z * AL_B_HPM; hero.attribute[3] = hero.attribute[3] + z * AL_B_MPM;
  hero.attribute[4] = hero.attribute[4] + z * AL_B_STR; hero.attribute[5] = hero.attribute[5] + z * AL_B_DEX;
  hero.protection[1] = hero.protection[1] + z * AL_B_PW; hero.protection[2] = hero.protection[2] + z * AL_B_PW; hero.protection[6] = hero.protection[6] + z * AL_B_PW;
  hero.protection[3] = hero.protection[3] + z * AL_B_PF; hero.protection[5] = hero.protection[5] + z * AL_B_PM;
  if (hero.attribute[0] > hero.attribute[1]) { hero.attribute[0] = hero.attribute[1]; };
  if (hero.attribute[2] > hero.attribute[3]) { hero.attribute[2] = hero.attribute[3]; };
};
func void AL_BUFFEND() {
  if (AL_B_T > 0) { AL_BUFFADD(-1); };
  AL_B_T = 0; AL_B_HPM = 0; AL_B_MPM = 0; AL_B_STR = 0; AL_B_DEX = 0; AL_B_PW = 0; AL_B_PF = 0; AL_B_PM = 0;
};
func void AL_DRINK() {
  if (Npc_IsPlayer(self) == 0) { Npc_ChangeAttribute(self, ATR_HITPOINTS, 50); return; };
  if (AL_TEMP > 0) {
    AL_BUFFEND();
    AL_B_HPM = AL_HPM; AL_B_MPM = AL_MPM; AL_B_STR = AL_STR; AL_B_DEX = AL_DEX; AL_B_PW = AL_PW; AL_B_PF = AL_PF; AL_B_PM = AL_PM; AL_B_T = AL_DUR;
    AL_BUFFADD(1);
    if (AL_HPM > 0) { Npc_ChangeAttribute(self, ATR_HITPOINTS, AL_HPM); }; if (AL_MPM > 0) { Npc_ChangeAttribute(self, ATR_MANA, AL_MPM); };
    if (AL_SPD > 0) { Mdl_ApplyOverlayMdsTimed(self, "HUMANS_SPRINT.MDS", AL_DUR * 1000); };
  } else {
    if (AL_STR > 0) { B_RaiseAttribute(self, ATR_STRENGTH, AL_STR); }; if (AL_DEX > 0) { B_RaiseAttribute(self, ATR_DEXTERITY, AL_DEX); };
    if (AL_MPM > 0) { B_RaiseAttribute(self, ATR_MANA_MAX, AL_MPM); Npc_ChangeAttribute(self, ATR_MANA, AL_MPM); };
    if (AL_HPM > 0) { B_RaiseAttribute(self, ATR_HITPOINTS_MAX, AL_HPM); Npc_ChangeAttribute(self, ATR_HITPOINTS, AL_HPM); };
  };
  // trucizna rani, ale nie zabija
  if (AL_HP < 0) { if (hero.attribute[0] + AL_HP < 1) { AL_HP = 1 - hero.attribute[0]; }; };
  if (AL_HP != 0) { Npc_ChangeAttribute(self, ATR_HITPOINTS, AL_HP); };
  if (AL_MP != 0) { Npc_ChangeAttribute(self, ATR_MANA, AL_MP); };
};
D
for my $k(1..$SLOTS){ print <<D }
func void AL_USE$k() { AL_LP$k(); AL_DRINK(); };
instance ITPO_ALCHEMIA_$k(C_ITEM) {
  name = NAME_TRANK; mainflag = ITEM_KAT_POTIONS; flags = ITEM_MULTI; material = MAT_GLAS; on_state[0] = AL_USE$k; scemename = "POTIONFAST"; wear = WEAR_EFFECT; effect = "SPELLFX_ITEMGLIMMER";
  AL_LP$k(); AL_DESCRIBE(); value = AL_VAL; visual = AL_VIS; description = AL_TITLE;
  text[0] = AL_L0; text[1] = AL_L1; text[2] = AL_L2; text[3] = AL_L3; text[4] = AL_L4; text[5] = NAME_VALUE; count[5] = AL_VAL;
};
D
# szukanie i zapis miejsca w puli
print "func int AL_SAMERECIPE(".join(', ',map{"var int $_"}map{lc}@R).") { if (".join(' && ',map{"AL_$_ == ".lc}@R).") { return 1; }; return 0; };\n";
print "func void AL_STORE() {\n  AL_FOUND = 0;\n";
for my $k(1..$SLOTS){ print "  if (AL_P${k}_USED > 0) { if (AL_SAMERECIPE(".join(', ',map{"AL_P${k}_$_"}@R).")) { if (".join(' && ',map{"AL_P${k}_$_ == AL_$_"}@F).") { AL_FOUND = $k; AL_P${k}_USED = 1; } else { AL_P${k}_USED = 2; }; }; };\n" }
print "  if (AL_FOUND > 0) { return; };\n"; print "  if (AL_P${_}_USED == 0) { AL_FOUND = $_; AL_SP$_(); return; };\n" for 1..$SLOTS;
print "  if (AL_P${_}_USED == 2 && Npc_HasItems(hero, ITPO_ALCHEMIA_$_) == 0) { AL_FOUND = $_; AL_SP$_(); return; };\n" for 1..$SLOTS; print "  if (Npc_HasItems(hero, ITPO_ALCHEMIA_$_) == 0) { AL_FOUND = $_; AL_SP$_(); return; };\n" for 1..$SLOTS; print "};\n";
print "func void AL_GIVE() {\n"; print "  if (AL_FOUND == $_) { CreateInvItems(hero, ITPO_ALCHEMIA_$_, 1); };\n" for 1..$SLOTS; print "};\n";
print "func void AL_TAKE(var int id, var int c) { if (c > 0) { AL_LOADING(id); Npc_RemoveInvItems(hero, AL_I_ITEM, c); }; };\nfunc int AL_HAVE(var int id, var int c) { if (c <= 0) { return 1; }; AL_LOADING(id); if (Npc_HasItems(hero, AL_I_ITEM) >= c) { return 1; }; return 0; };\n";
print <<'D';
func int AL_HAVEALL() { if (AL_HAVE(AL_S1, AL_C1) && AL_HAVE(AL_S2, AL_C2) && AL_HAVE(AL_S3, AL_C3) && AL_HAVE(AL_S4, AL_C4) && AL_HAVE(AL_S5, AL_C5)) { return 1; }; return 0; };
// zwraca 1, gdy kociol przyjal skladnik (piec miejsc, takie same skladniki lacza sie w jednym)
func int AL_ADD(var int id, var int c) {
  if (AL_S1 == id) { AL_C1 = AL_C1 + c; return 1; }; if (AL_S2 == id) { AL_C2 = AL_C2 + c; return 1; }; if (AL_S3 == id) { AL_C3 = AL_C3 + c; return 1; }; if (AL_S4 == id) { AL_C4 = AL_C4 + c; return 1; }; if (AL_S5 == id) { AL_C5 = AL_C5 + c; return 1; };
  if (AL_C1 == 0) { AL_S1 = id; AL_C1 = c; return 1; }; if (AL_C2 == 0) { AL_S2 = id; AL_C2 = c; return 1; }; if (AL_C3 == 0) { AL_S3 = id; AL_C3 = c; return 1; }; if (AL_C4 == 0) { AL_S4 = id; AL_C4 = c; return 1; }; if (AL_C5 == 0) { AL_S5 = id; AL_C5 = c; return 1; };
  return 0;
};
// ---- stol alchemiczny
func int PC_ALCHEMIA_Condition() {
  if (AL_ON == 1 && PLAYER_MOBSI_PRODUCTION == MOBSI_POTIONALCHEMY && SPECIALSTART == 0 && MANASTART == 0 && HEALTHSTART == 0 && TABAKSTART == 0 && BOOZESTART == 0) { return 1; };
  return 0;
};
D
print <<'D';
func string AL_POTLINE() {
  var string s; s = "";
D
print "  if (AL_C$_ > 0) { AL_LOADING(AL_S$_); if (Hlp_StrCmp(s, \"\") == 0) { s = AL_CAT(s, \", \"); }; s = AL_CATI(AL_CAT(AL_CAT(s, AL_NAME), \" x\"), AL_C$_); };\n" for 1..5;
print "  return s;\n};\n";
print <<'D';
func void AL_MENU() {
  var int left; var string t;
  Info_ClearChoices(PC_ALCHEMIA);
  if (AL_KAT == 0) { Info_AddChoice(PC_ALCHEMIA, "(Zakończ mieszanie)", AL_CH_EXIT); } else { Info_AddChoice(PC_ALCHEMIA, DIALOG_BACK, AL_CH_K0); };
  if (AL_KAT == 0) {
    if (AL_P1_USED > 0) { Info_AddChoice(PC_ALCHEMIA, "Księga receptur", AL_CH_BOOK); };
    if (AL_C1 > 0) { Info_AddChoice(PC_ALCHEMIA, "Opróżnij kociołek", AL_CH_CLEAR); };
    Info_AddChoice(PC_ALCHEMIA, "Dodaj miksturę", AL_CH_K4); Info_AddChoice(PC_ALCHEMIA, "Dodaj minerał", AL_CH_K3); Info_AddChoice(PC_ALCHEMIA, "Dodaj część zwierzęcia", AL_CH_K2); Info_AddChoice(PC_ALCHEMIA, "Dodaj roślinę", AL_CH_K1);
  };
D
for my $j(reverse 1..@I){ print "  if (AL_KAT == $I[$j-1]{g}) { AL_LOADING($j); left = Npc_HasItems(hero, $I[$j-1]{it}) - AL_USED($j); if (left > 0) { t = AL_CAT(AL_CAT(AL_CATI(AL_CAT(AL_NAME, \" (\"), left), \"): \"), AL_EFF); Info_AddChoice(PC_ALCHEMIA, t, AL_CH_I$j); }; };\n" }
print <<'D';
  AL_COMPUTE();
  if (AL_C1 > 0) {
    if (AL_OK == 2) { t = "Za dużo minerałów! Dodaj roślin. W kociołku: "; }
    else if (AL_OK == 1) { t = "Uwarz miksturę z: "; }
    else { t = "Za mało składników. W kociołku: "; };
    t = AL_CAT(t, AL_POTLINE()); Info_AddChoice(PC_ALCHEMIA, t, AL_CH_BREW);
  };
  if (AL_LAST > 0) {
    AL_LOADING(AL_LAST); left = Npc_HasItems(hero, AL_I_ITEM) - AL_USED(AL_LAST);
    if (left >= 5) { Info_AddChoice(PC_ALCHEMIA, AL_CAT("Dorzuć jeszcze 5x ", AL_NAME), AL_CH_MORE5); };
    if (left >= 1) { Info_AddChoice(PC_ALCHEMIA, AL_CAT("Dorzuć jeszcze 1x ", AL_NAME), AL_CH_MORE1); };
  };
};
func void AL_CHOOSE(var int id, var int c) {
  if (AL_ADD(id, c)) { AL_LAST = id; } else { Print("Kociołek mieści najwyżej pięć rodzajów składników."); };
  AL_MENU();
};
func void AL_CH_MORE1() { AL_CHOOSE(AL_LAST, 1); };
func void AL_CH_MORE5() { AL_CHOOSE(AL_LAST, 5); };
func void AL_CH_EXIT() { AL_EMPTY(); Info_ClearChoices(PC_ALCHEMIA); };
func void AL_CH_CLEAR() { AL_EMPTY(); AL_MENU(); };
D
print "func void AL_CH_K$_() { AL_KAT = $_; AL_LAST = 0; AL_MENU(); };\n" for 0..4; print "func void AL_CH_I$_() { AL_CHOOSE($_, 1); };\n" for 1..@I;
print <<'D';
func void AL_CH_BREW() {
  AL_COMPUTE();
  if (AL_OK != 1 || AL_HAVEALL() == 0) { Print(PRINT_PRODITEMSMISSING); AL_MENU(); return; };
  AL_STORE();
  if (AL_FOUND == 0) { Print("Najpierw zużyj część swoich mikstur."); AL_MENU(); return; };
D
print "  AL_TAKE(AL_S$_, AL_C$_);\n" for 1..5;
print <<'D';
  AL_COMPUTE(); AL_GIVE(); AL_DESCRIBE();
  Print(PRINT_ALCHEMYSUCCESS); Print(AL_TITLE);
  if (Hlp_StrCmp(AL_L0, "") == 0) { Print(AL_L0); }; if (Hlp_StrCmp(AL_L1, "") == 0) { Print(AL_L1); }; if (Hlp_StrCmp(AL_L2, "") == 0) { Print(AL_L2); }; if (Hlp_StrCmp(AL_L3, "") == 0) { Print(AL_L3); }; if (Hlp_StrCmp(AL_L4, "") == 0) { Print(AL_L4); };
  AL_EMPTY(); Info_ClearChoices(PC_ALCHEMIA); B_EndProductionDialog();
};
func void AL_CH_BOOK() {
  var string t; AL_EMPTY(); Info_ClearChoices(PC_ALCHEMIA); Info_AddChoice(PC_ALCHEMIA, DIALOG_BACK, AL_CH_K0);
D
print "  if (AL_P${_}_USED == 1) { ".join(' ',map{my $r=$_;"AL_$r = AL_P\${K}_$r;"}@R)=~s/\$\{K\}/$_/gr." AL_LP$_(); AL_DESCRIBE(); t = AL_CAT(AL_CAT(AL_TITLE, \": \"), AL_POTLINE()); if (AL_HAVEALL() == 0) { t = AL_CAT(\"(brak) \", t); }; Info_AddChoice(PC_ALCHEMIA, t, AL_CH_R$_); };\n" for 1..$SLOTS;
print "  AL_EMPTY();\n};\nfunc void AL_RECIPE() { if (AL_HAVEALL()) { AL_KAT = 0; AL_LAST = 0; AL_MENU(); } else { Print(PRINT_PRODITEMSMISSING); AL_CH_BOOK(); }; };\n";
for my $k(1..$SLOTS){ print "func void AL_CH_R$k() { ".join(' ',map{"AL_$_ = AL_P${k}_$_;"}@R)." AL_RECIPE(); };\n" }
print <<'D';
func void PC_ALCHEMIA_Info() { AL_EMPTY(); AL_KAT = 0; AL_MENU(); };
instance PC_ALCHEMIA(C_INFO) { npc = PC_HERO; nr = 1; condition = PC_ALCHEMIA_Condition; information = PC_ALCHEMIA_Info; permanent = 1; description = "Mieszaj własne składniki"; };
// ---- wywolywane przez silnik co sekunde gry (GameScript::tickAlchemy)
func void AL_TICK(var int s, var int on) {
  AL_ON = on;
  if (hero.guild >= GIL_SEPERATOR_HUM) { return; };
  if (AL_B_T > 0) {
    if (AL_B_T > s) { AL_B_T = AL_B_T - s; } else { AL_BUFFEND(); Print("Mikstura przestała działać."); };
  };
};
D
__DATA__
1|ITPL_HEALTH_HERB_01|r|0|Roślina lecznicza|HP=10
1|ITPL_HEALTH_HERB_02|r|0|Ziele lecznicze|HP=20
1|ITPL_HEALTH_HERB_03|r|0|Korzeń leczniczy|HP=30
1|ITPL_MANA_HERB_01|r|0|Ognista pokrzywa|MP=10
1|ITPL_MANA_HERB_02|r|0|Ogniste ziele|MP=15
1|ITPL_MANA_HERB_03|r|0|Ognisty korzeń|MP=20
1|ITPL_BLUEPLANT|r|0|Niebieski bez|HP=5 MP=5
1|ITPL_FORESTBERRY|r|0|Leśna jagoda|HP=5
1|ITPL_PLANEBERRY|r|0|Polna jagoda|HP=5
1|ITPL_BEET|r|0|Rzepa|HP=2
1|ITPL_MUSHROOM_02|r|0|Mięso kopacza|HP=15
1|ITPL_TEMP_HERB|r|0|Rdest polny|HP=5 MP=5
1|ITPL_MUSHROOM_01|t|240|Ciemny grzyb|HP=5 MPM=4
1|ITPL_SWAMPHERB|t|240|Bagienne ziele|MP=10 PM=4
1|ITPL_SPEED_HERB_01|t|300|Zębate ziele|SPD=1
1|ITPL_PERM_HERB|p|0|Szczaw królewski|HP=5 HPM=10
1|ITPL_STRENGTH_HERB_01|p|0|Smoczy korzeń|STR=2
1|ITPL_DEX_HERB_01|p|0|Goblinie jagody|DEX=2
2|ITAT_MEATBUGFLESH|r|0|Owadzie mięso|HP=10
2|ITAT_TEETH|t|240|Kły|STR=3
2|ITAT_CLAW|t|240|Pazury|DEX=3
2|ITAT_WING|t|240|Skrzydła|DEX=5
2|ITAT_STING|t|240|Żądło|HP=-20 STR=5
2|ITAT_BUGMANDIBLES|t|240|Żuwaczki polnej bestii|PW=3
2|ITAT_GOBLINBONE|t|240|Kość goblina|DEX=2
2|ITAT_SKELETONBONE|t|240|Kość szkieletu|MPM=5
2|ITAT_LURKERCLAW|t|240|Pazur topielca|DEX=6
2|ITAT_CRAWLERMANDIBLES|t|240|Żuwaczki pełzacza|HP=-10 STR=6
2|ITAT_CRAWLERPLATE|t|300|Płyty pancerza pełzacza|PW=8
2|ITAT_WARANFIRETONGUE|t|300|Język ognistego jaszczura|PF=10
2|ITAT_SHARKTEETH|t|240|Kły błotnego węża|STR=8
2|ITAT_DRGSNAPPERHORN|t|240|Róg smoczego zębacza|STR=10
2|ITAT_SHADOWHORN|t|300|Róg cieniostwora|STR=12
2|ITAT_TROLLTOOTH|t|300|Kieł trolla|STR=15
2|ITAT_STONEGOLEMHEART|t|300|Serce kamiennego golema|PW=15
2|ITAT_FIREGOLEMHEART|t|300|Serce ognistego golema|PF=25
2|ITAT_ICEGOLEMHEART|t|300|Serce lodowego golema|PM=15
2|ITAT_DEMONHEART|t|300|Serce demona|HP=-30 MPM=30
2|ITAT_DRAGONBLOOD|t|300|Smocza krew|HPM=30 STR=10
2|ITAT_DRAGONSCALE|t|300|Smocze łuski|PW=12 PF=12
3|ITMI_SULFUR|t|180|Siarka|PF=5
3|ITMI_COAL|t|180|Węgiel|PF=3
3|ITMI_PITCH|t|180|Smoła|PW=3
3|ITMI_QUARTZ|t|180|Kwarcyt|PW=4
3|ITMI_ROCKCRYSTAL|t|180|Skała krystaliczna|PM=5
3|ITMI_AQUAMARINE|t|240|Akwamaryn|PM=10
3|ITMI_DARKPEARL|p|0|Czarna perła|MPM=3
4|ITPO_HEALTH_01|r|0|Esencja lecznicza|HP=50
4|ITPO_HEALTH_02|r|0|Ekstrakt leczniczy|HP=70
4|ITPO_HEALTH_03|r|0|Eliksir leczniczy|HP=100
4|ITPO_MANA_01|r|0|Esencja many|MP=50
4|ITPO_MANA_02|r|0|Ekstrakt many|MP=75
4|ITPO_MANA_03|r|0|Eliksir many|MP=100

1|ITFO_PLANTS_BERRYS_01|r|0|Jagody|HP=10
1|ITFO_PLANTS_FLAMEBERRY_01|t|180|Ogniocierń|HP=5 PF=3
1|ITFO_PLANTS_SERAPHIS_01|r|0|Serafis|HP=14
1|ITFO_PLANTS_VELAYIS_01|r|0|Velais|HP=16
1|ITFO_PLANTS_MOUNTAINMOOS_01|r|0|Górski mech|HP=18
1|ITFO_PLANTS_MOUNTAINMOOS_02|t|180|Mech nagrobny|HP=10 PM=3
1|ITFO_PLANTS_NIGHTSHADOW_01|t|240|Psianka|HP=-10 DEX=4
1|ITFO_PLANTS_NIGHTSHADOW_02|t|240|Kocianka|DEX=3
1|ITFO_PLANTS_ORCHERB_01|t|240|Orkowe ziele|STR=4
1|ITFO_PLANTS_ORCHERB_02|t|240|Liść dębu|PW=3
1|ITFO_PLANTS_MUSHROOM_01|t|240|Piekielnik|HP=5 MPM=3
1|ITFO_PLANTS_MUSHROOM_02|r|0|Gorzki chleb|HP=15
1|ITFO_PLANTS_HERB_01|r|0|Zioła uzdrawiające (słabe)|HP=30
1|ITFO_PLANTS_HERB_02|r|0|Zioła uzdrawiające|HP=39
1|ITFO_PLANTS_HERB_03|r|0|Zioła uzdrawiające (silne)|HP=49
1|ITFO_PLANTS_BLOODWOOD_01|r|0|Nasienie czerwonego buka|MP=5
1|ITFO_PLANTS_TOWERWOOD_01|r|0|Nasienie wysokiego dębu|MP=10
1|ITFO_PLANTS_RAVENHERB_01|r|0|Krucze ziele|MP=15
1|ITFO_PLANTS_RAVENHERB_02|r|0|Czarne ziele|MP=20
1|ITFO_PLANTS_STONEROOT_01|r|0|Twardzień|MP=25
1|ITFO_PLANTS_STONEROOT_02|r|0|Dragrot|MP=30
1|ITFO_PLANTS_TROLLBERRYS_01|t|300|Trolest|HP=-10 STR=8
1|ITMI_PLANTS_SWAMPHERB_01|t|240|Bagienne ziele z Kolonii|MP=10 PM=4
2|ITAT_MEATBUG_01|r|0|Mięso chrząszcza|HP=4
2|ITAT_TEETH_01|t|240|Kły (Kolonia)|STR=3
2|ITAT_CLAWS_01|t|240|Pazury (Kolonia)|DEX=3
2|ITAT_BLOODFLY_01|t|240|Skrzydła krwiopijcy|DEX=5
2|ITAT_BLOODFLY_02|t|240|Żądło krwiopijcy|HP=-20 STR=5
2|ITAT_LURKER_01|t|240|Pazury topielca|DEX=6
2|ITAT_CRAWLER_01|t|240|Wnętrzności pełzacza|MPM=6
2|ITAT_CRAWLER_02|t|300|Płytka z pancerza pełzacza|PW=8
2|ITAT_WARAN_01|t|300|Język Ognia|PF=10
2|ITAT_SWAMPSHARK_02|t|240|Kły błotnego węża z Kolonii|STR=8
2|ITAT_SHADOW_02|t|300|Róg cieniostwora z Kolonii|STR=12
2|ITAT_TROLL_02|t|300|Kieł trolla z Kolonii|STR=15
2|ITAT_ICEGOLEM_02|t|240|Fragment lodowego golema|PM=5
3|ITMI_ALCHEMY_SULPHUR_01|t|180|Siarka z Kolonii|PF=5
3|ITMI_ALCHEMY_QUICKSILVER_01|t|180|Rtęć|HP=-20 PM=6
3|ITMI_ALCHEMY_SALT_01|t|180|Sól|PW=3
2|ITMI_ALCHEMY_MOLERATLUBRIC_01|t|240|Sadło kretoszczura|PF=3
4|ITMI_ALCHEMY_ALCOHOL_01|t|180|Czysty alkohol|HP=-5 STR=3
4|ITMI_ALCHEMY_SYRIANOIL_01|t|180|Olej syrianiczny|DEX=3
4|ITFO_POTION_HEALTH_01|r|0|Esencja uzdrawiająca|HP=50
4|ITFO_POTION_HEALTH_02|r|0|Wyciąg uzdrawiający|HP=70
4|ITFO_POTION_HEALTH_03|r|0|Eliksir uzdrawiający|HP=100
4|ITFO_POTION_MANA_01|r|0|Esencja magicznej energii|MP=30
4|ITFO_POTION_MANA_02|r|0|Wyciąg magicznej energii|MP=50
4|ITFO_POTION_MANA_03|r|0|Eliksir magicznej energii|MP=70
