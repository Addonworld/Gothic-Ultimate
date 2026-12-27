# pakuje nagrania w jeden plik, ktory silnik czyta od razu:  perl pakuj_glosy.pl <folder glosy> <plik glosy.pak>
# uklad: "GSPAK1\n\0", liczba plikow, rozmiar spisu, spis (dlugosc nazwy, nazwa bez .wav, miejsce, rozmiar), nagrania
use strict; my ($d,$o)=@ARGV; opendir my $h,$d or die "$d: $!"; my @f=sort grep { /\.wav$/i && -s "$d/$_" } readdir $h; die "brak nagran w $d" unless @f;
my @n=map { s/\.wav$//ir } @f; my $spis=0; $spis+=9+length for @n; my $m=16+$spis;
open my $w,'>:raw',"$o.tmp" or die "$o: $!"; print $w "GSPAK1\n\0",pack('VV',scalar @f,$spis);
for my $i (0..$#f) { my $r=-s "$d/$f[$i]"; print $w pack('C',length $n[$i]),$n[$i],pack('VV',$m,$r); $m+=$r }
for (@f) { open my $r,'<:raw',"$d/$_" or die; local $/; print $w scalar <$r> }
close $w or die; die "zly rozmiar" if $m!=-s "$o.tmp"; rename "$o.tmp",$o or die; print scalar(@f)," nagran, ",int($m/1048576)," MB: $o\n";
