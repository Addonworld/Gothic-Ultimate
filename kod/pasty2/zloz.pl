# sklada teksty/*.txt i id/*.id w pasty/kwestie/*.txt:  perl zloz.pl   (z folderu pasty2)
use strict; use utf8; use open qw(:std :encoding(UTF-8));
my %p=qw(diego PC_THIEF gorn PC_FIGHTER milten PC_MAGE lester PC_PSIONIC lares ORG_801_LARES lee SLD_700_LEE saturas KDW_600_SATURAS xardas KDF_404_XARDAS torlof SLD_737_TORLOF
cavalorn STT_336_CAVALORN buster ORG_833_BUSTER cord SLD_709_CORD riordian KDW_605_RIORDIAN angar GUR_1202_CORANGAR merdarion GLOS_06 myxir GLOS_12 nefarius KDW_603_NEFARIUS wolf ORG_855_WOLF
cipher ORG_873_CIPHER snaf VLK_581_SNAF fisk STT_311_FISK huno VLK_538_HUNO jarvis SLD_728_JARVIS dexter STT_329_DEXTER urshak ORC_2200_SHAMAN fortuno NOV_1357_FORTUNO scatty GRD_210_SCATTY
cronos KDW_604_CRONOS gestath GLOS_09 senyan SFB_1000_SENYAN thorus GRD_200_THORUS bloodwyn GRD_233_BLOODWYN raven EBR_105_RAVEN grimes VLK_586_GRIMES);
my ($ile,%b)=(0);
for my $n (sort keys %p) {
  open my $i,'<',"id/$n.id" or die $n; my %id=map { s/\s+$//; split /\t/,$_,2 } <$i>;
  open my $t,'<',"teksty/$n.txt" or die $n; open my $o,'>:raw:encoding(UTF-8)',"pasty/kwestie/$p{$n}.txt" or die;
  print $o "# ".ucfirst($n)." ($p{$n})\n";
  while(<$t>) { s/\s+$//; next unless /^(\d+)\|(.+)$/; my $x=$id{$1} or die "$n $1"; warn "dwa razy $x\n" if $b{$x}++; print $o "$x\t$2\n"; $ile++ }
}
print "kwestii $ile\n";
