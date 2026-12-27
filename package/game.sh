TITLE="GTA: Vice City" DISC_ID=SLUS_205.52 DISC_MB=2300 DISC_LAST=data
NEEDS=(data/gta_vc.dat models/gta3.img)
disc_make() { ./ps2import "$1" "$2" gamefiles && echo "made from the PlayStation 2's disc" > "$2/additions.txt"; }
prepare() {
	[ "$(head -c 9 game/additions.txt 2> /dev/null)" = "made from" ] || add_files || return 1
	[ -f game/reVC.ini ] && grep -q '^FrameLimiter=' game/reVC.ini || cat reVC.ini.default >> game/reVC.ini # settings: the menu changes them
}
play() { (cd game && RW_VK_CACHE_DIR=$GAMEDIR/cache exec ../reVC); }
