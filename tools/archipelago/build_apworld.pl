#!/usr/bin/perl
# Pack tomba_recomp/ into tomba_recomp.apworld and install it into Archipelago's custom_worlds.
#   perl build.pl            build + install (the installed copy is backed up once)
#   perl build.pl --no-install
#   perl build.pl --test     build + install + generate Players/Tomba!.yaml with --skip_output
use strict;
use warnings;
use File::Find;
use File::Copy;
use IO::Compress::Zip qw(:all);
use Cwd qw(abs_path);

my $AP      = 'D:/Software/Archipelago';
my $root    = abs_path($0 =~ m{^(.*)[/\\]} ? $1 : '.');
chdir $root or die "chdir $root: $!";

my @files;
find({ no_chdir => 1, wanted => sub {
    return if -d $_;
    return if m{/__pycache__/} || /\.pyc$/;
    push @files, $_;
} }, 'tomba_recomp');
@files = sort @files;

my $out = 'tomba_recomp.apworld';
my $zip = IO::Compress::Zip->new($out, Name => $files[0], Method => ZIP_CM_DEFLATE)
    or die "zip: $ZipError";
my $first = 1;
for my $f (@files) {
    open my $fh, '<:raw', $f or die "$f: $!";
    local $/;
    my $data = <$fh>;
    close $fh;
    $zip->newStream(Name => $f, Method => ZIP_CM_DEFLATE) unless $first;
    $first = 0;
    print $zip $data;
}
$zip->close;
printf "built %s (%d files)\n", $out, scalar @files;

exit 0 if grep { $_ eq '--no-install' } @ARGV;

my $dest = "$AP/custom_worlds/tomba_recomp.apworld";
my $bak  = "$AP/custom_worlds/tomba_recomp.apworld.before-tombaap";
if (-e $dest && !-e $bak) {
    copy($dest, $bak) or die "backup: $!";
    print "backed up the installed apworld to $bak\n";
}
# The world used to ship as tomba.apworld: both register "Tomba!", so the old one has to go.
my $old = "$AP/custom_worlds/tomba.apworld";
if (-e $old) {
    move($old, "$old.old") or die "move $old aside: $! (is Archipelago running?)\n";
    print "moved the old $old to $old.old\n";
}
copy($out, $dest) or die "install: $! (is Archipelago running?)\n";
print "installed to $dest\n";

if (grep { $_ eq '--test' } @ARGV) {
    my $players = "$root/test_players";
    die "no $players folder with a yaml in it\n" unless -d $players;
    chdir $AP or die;
    (my $win = $root) =~ s{^/(\w)/}{uc($1) . ':/'}e;
    my $cmd = qq{"$AP/ArchipelagoGenerate.exe" --player_files_path "$win/test_players" --outputpath "$win/test_output" --skip_output};
    print "$cmd\n";
    system($cmd) == 0 or die "generation failed\n";
}
