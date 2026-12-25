// ps2import: makes a game folder for reVC from a disc image of the PS2 version of
// Grand Theft Auto: Vice City. No files of the PC version are needed.
//
//	ps2import DISC.iso NEW_FOLDER [GAMEFILES]
//
// GAMEFILES is reVC's own gamefiles folder (default: the one of the source tree).
// Nothing is downloaded and the disc image is only read.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef DISC_IMAGE	// the packages for handhelds: reads .chd files, too (PortMaster-Ports, disc/image.h)
#include DISC_IMAGE
#else
typedef std::ifstream DiscFile;
#endif

namespace fs = std::filesystem;
typedef std::vector<uint8_t> Bytes;
typedef std::vector<int16_t> Pcm;

static const char *missionNames[] = {
#include "missions.inc"
};
static const int NUM_MISSIONS = sizeof(missionNames)/sizeof(missionNames[0]);

[[noreturn]] static void fail(const std::string &s) { throw std::runtime_error(s); }

static std::string
lower(std::string s)
{
	for(char &c : s) if(c >= 'A' && c <= 'Z') c += 'a'-'A';
	return s;
}

static uint32_t
rd32(const Bytes &b, size_t p)
{
	if(p > b.size() || b.size()-p < 4) fail("a file ends too early");
	return b[p] | b[p+1]<<8 | b[p+2]<<16 | (uint32_t)b[p+3]<<24;
}

static void
put32(Bytes &b, uint32_t v)
{
	for(int i = 0; i < 4; i++) b.push_back(v>>i*8);
}

static void set32(Bytes &b, size_t p, uint32_t v) { rd32(b, p); for(int i = 0; i < 4; i++) b[p+i] = v>>i*8; }
static float rdf(const Bytes &b, size_t p) { uint32_t v = rd32(b, p); float f; memcpy(&f, &v, 4); return f; }
static void setf(Bytes &b, size_t p, float f) { uint32_t v; memcpy(&v, &f, 4); set32(b, p, v); }
static std::string
str(const Bytes &b, size_t p, size_t n)
{
	std::string s;
	for(size_t i = 0; i < n && p+i < b.size() && b[p+i]; i++) s += (char)b[p+i];
	return s;
}

static Bytes
readFile(const fs::path &p)
{
	std::ifstream f(p, std::ios::binary);
	if(!f) fail("can't open " + p.string());
	return Bytes(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

static void
writeFile(const fs::path &p, const void *data, size_t size)
{
	fs::create_directories(p.parent_path());
	std::ofstream f(p, std::ios::binary);
	f.write((const char*)data, size);
	f.close();
	if(!f) fail("can't write " + p.string() + " (disk full?)");
}
static void writeFile(const fs::path &p, const Bytes &b) { writeFile(p, b.data(), b.size()); }

/*
 * The disc image (ISO 9660)
 */

struct Disc
{
	struct Entry { uint64_t pos; uint32_t size; };
	DiscFile f;
	std::map<std::string, Entry> files;	// lower case, with /

	Bytes
	read(uint64_t pos, uint32_t size)
	{
		Bytes b(size);
		f.clear();
		f.seekg(pos);
		f.read((char*)b.data(), size);
		if((uint64_t)f.gcount() != size) fail("the disc image is incomplete");
		return b;
	}
	void
	walk(uint32_t sector, uint32_t size, const std::string &path, int depth)
	{
		if(depth > 8 || size > 16<<20) fail("this isn't a valid disc image");
		Bytes d = read((uint64_t)sector*2048, size);
		for(size_t p = 0; p < d.size();){
			size_t len = d[p];
			if(len == 0){	// entries don't cross sectors
				p = (p/2048 + 1)*2048;
				continue;
			}
			if(len < 34 || p+len > d.size() || 33u+d[p+32] > len) fail("this isn't a valid disc image");
			std::string n((char*)&d[p+33], d[p+32]);
			uint32_t s = rd32(d, p+2), l = rd32(d, p+10);
			bool dir = d[p+25] & 2;
			p += len;
			if(n == std::string(1, '\0') || n == "\1") continue;
			n = lower(n.substr(0, n.find(';')));
			// names become paths below: only plain ones
			if(n.empty() || n == "." || n == ".." || n.find_first_of("/\\:") != std::string::npos || n.find('\0') != std::string::npos)
				fail("a file on the disc has an invalid name");
			if(dir) walk(s, l, path+n+"/", depth+1);
			else files[path+n] = { (uint64_t)s*2048, l };
		}
	}
	Disc(const fs::path &p) : f(p, std::ios::binary)
	{
		if(!f) fail("can't open " + p.string());
		Bytes d = read(16*2048, 2048);
		if(memcmp(&d[1], "CD001", 5) != 0) fail("this isn't a disc image with 2048 byte sectors (.iso)");
		walk(rd32(d, 156+2), rd32(d, 156+10), "", 0);
	}
	bool has(const std::string &n) { return files.count(n) != 0; }
	Bytes
	get(const std::string &n)
	{
		if(!has(n)) fail("the disc has no " + n);
		return read(files[n].pos, files[n].size);
	}
	void
	extract(const std::string &n, const fs::path &to)
	{
		Entry e = files.at(n);
		fs::create_directories(to.parent_path());
		std::ofstream o(to, std::ios::binary);
		for(uint32_t p = 0; p < e.size;){
			uint32_t l = std::min(e.size-p, 8u<<20);
			Bytes b = read(e.pos+p, l);
			o.write((char*)b.data(), l);
			p += l;
		}
		o.close();
		if(!o) fail("can't write " + to.string() + " (disk full?)");
	}
};

/*
 * Sounds. The PS2 version has 67 banks of ADPCM, the PC version one big file of PCM.
 * The order in it is that of the banks, except that the voices (bank 2) come last and
 * the mission speech behind them is in files of its own.
 */

struct Sound { Pcm pcm; uint32_t rate = 22050; int loop = -1; };

struct Bank
{
	Bytes sdt, raw;
	int count() const { return sdt.size()/12; }
	Sound
	get(int i, bool padded) const
	{
		static const int coef[5][2] = { { 0, 0 }, { 60, 0 }, { 115, -52 }, { 98, -55 }, { 122, -60 } };
		Sound s;
		uint32_t pos = rd32(sdt, i*12), size = rd32(sdt, i*12+4);
		s.rate = rd32(sdt, i*12+8);
		if(size != 0 && (pos > raw.size() || size > raw.size()-pos)) fail("a sound bank is damaged");
		int a = 0, b = 0;
		// the first block is always empty
		for(uint32_t p = pos+16; p+16 <= pos+size; p += 16){
			int shift = raw[p]&15, filter = std::min(raw[p]>>4, 4);
			if(raw[p+1] == 7) break;	// end mark, no sound
			if(raw[p+1] == 6) s.loop = s.pcm.size();
			for(int j = 4; j < 32; j++){
				int n = raw[p+j/2]>>(j&1)*4 & 15;
				if(n > 7) n -= 16;
				int v = (n*4096>>shift) + ((a*coef[filter][0] + b*coef[filter][1] + 32)>>6);
				v = std::max(-32768, std::min(32767, v));
				b = a;
				a = v;
				s.pcm.push_back(v);
			}
		}
		if(padded){	// to whole sectors
			size_t n = s.pcm.size();
			while(n > 0 && abs(s.pcm[n-1]) <= 8) n--;
			s.pcm.resize(n);
		}
		if(s.pcm.empty()) s.pcm.resize(28);
		if(s.rate == 0) s.rate = 22050;
		return s;
	}
};

static const int NUM_BANKS = 67;
static const int FIRST_VOICE = 524, NUM_SAMPLES = 9941;	// of the PC version
static const size_t POLICE_NOISE = 190;	// SFX_POLICE_RADIO_MESSAGE_NOISE_1
static const size_t PED_BLOCKSIZE = 110000;	// the game's buffer for a voice, see sampman.h
static const int NUM_VOICES = NUM_SAMPLES-FIRST_VOICE;

// where the mission speech is in bank 2: from this file on, this much further
static const int missionShift[][2] = { { 0, 9417 }, { 119, 9419 }, { 190, 9423 }, { 638, 9430 }, { 985, 9438 }, { 986, 9442 } };

static void
wav(const fs::path &p, const Sound &s)
{
	Bytes b;
	uint32_t n = s.pcm.size()*2;
	auto tag = [&](const char *t) { b.insert(b.end(), t, t+4); };
	tag("RIFF"); put32(b, 36+n); tag("WAVE"); tag("fmt "); put32(b, 16); put32(b, 1 | 1<<16);
	put32(b, s.rate); put32(b, s.rate*2); put32(b, 2 | 16<<16); tag("data"); put32(b, n);
	for(int16_t v : s.pcm){ b.push_back(v); b.push_back((uint16_t)v>>8); }
	writeFile(p, b);
}

static void
convertSounds(Disc &disc, const fs::path &out)
{
	std::vector<Bank> banks(NUM_BANKS);
	int total = 0;
	for(int i = 0; i < NUM_BANKS; i++){
		std::string n = "audio/sfx/set" + std::to_string(i/10) + "/sfx" + std::to_string(i);
		banks[i].sdt = disc.get(n+".sdt");
		banks[i].raw = disc.get(n+".raw");
		// this one is listed but isn't on the disc, and the game doesn't use it
		if(i == 31) for(size_t p = 0; p+12 <= banks[i].sdt.size(); p += 12) set32(banks[i].sdt, p+4, 0);
		total += banks[i].count();
	}
	if(banks[0].count() != 294 || banks[2].count() != 10631 || total != 11081)
		fail("the sounds are arranged differently on this disc, only the American version (SLUS-20552) is known");

	std::vector<std::pair<int,int>> order;	// bank, number
	for(int i = 0; i < 198; i++) order.push_back({ 0, i });
	for(int i = 0; i < 68; i++) order.push_back({ 2, 10563+i });
	for(int i = 198; i < 276; i++) order.push_back({ 0, i });
	for(int i = 0; i < 12; i++) order.push_back({ 0, 276 + (i >= 6) + (i >= 9) });	// three radio dial sounds instead of twelve
	for(int i = 279; i < 294; i++) order.push_back({ 0, i });
	for(int b = 1; b < NUM_BANKS; b++)
		if(b != 2)
			for(int i = 0; i < (b == 31 ? 1 : banks[b].count()); i++) order.push_back({ b, i });
	if((int)order.size() != FIRST_VOICE) fail("the sounds are arranged differently on this disc");
	for(int i = 0; i < NUM_VOICES; i++) order.push_back({ 2, i });

	Bytes sdt;
	fs::create_directories(out/"audio");
	std::ofstream raw(out/"audio/sfx.raw", std::ios::binary);
	uint32_t pos = 0;
	for(size_t i = 0; i < order.size(); i++){
		bool voice = (int)i >= FIRST_VOICE;
		Sound s = banks[order[i].first].get(order[i].second, order[i].first == 2);
		if(voice && s.pcm.size() > PED_BLOCKSIZE/2) fail("a voice is too long");
		if(i == POLICE_NOISE){	// the game plays this one at a fixed speed, made for twice the rate
			Pcm twice;
			for(size_t j = 0; j < s.pcm.size(); j++){
				twice.push_back(s.pcm[j]);
				twice.push_back((s.pcm[j] + s.pcm[std::min(j+1, s.pcm.size()-1)])/2);
			}
			s.pcm = twice;
			s.rate *= 2;
			if(s.loop > 0) s.loop *= 2;
		}
		Bytes b;
		b.reserve(s.pcm.size()*2);
		for(int16_t v : s.pcm){ b.push_back(v); b.push_back((uint16_t)v>>8); }
		raw.write((char*)b.data(), b.size());
		put32(sdt, pos);
		put32(sdt, b.size());
		put32(sdt, s.rate);
		put32(sdt, s.loop > 0 ? s.loop*2 : 0);
		put32(sdt, s.loop >= 0 ? b.size()-2 : (uint32_t)-1);
		pos += b.size();
	}
	raw.close();
	if(!raw) fail("can't write the sounds (disk full?)");
	writeFile(out/"audio/sfx.sdt", sdt);

	for(int i = 0; i < NUM_MISSIONS; i++){
		int shift = 0;
		for(auto &m : missionShift) if(i >= m[0]) shift = m[1];
		wav(out/"audio"/lower(missionNames[i]), banks[2].get(i+shift, true));
	}
}

/*
 * Animations. The PC version has walking and running sideways and backwards for its
 * mouse controls. Make them from the ones that go forwards.
 */

struct Anim { std::string name; Bytes data; };	// data: the DGAN chunk
struct AnimFile
{
	Bytes head;
	std::vector<Anim> anims;

	static size_t pad(size_t n) { return (n+3)&~(size_t)3; }
	AnimFile(const Bytes &b)
	{
		if(str(b, 0, 4) != "ANPK") fail("unknown animation file");
		size_t p = 16+pad(rd32(b, 12));
		int n = rd32(b, 16);
		if(p > b.size()) fail("damaged animation file");
		head.assign(b.begin(), b.begin()+p);
		for(int i = 0; i < n; i++){
			if(str(b, p, 4) != "NAME") fail("damaged animation file");
			Anim a;
			uint32_t l = rd32(b, p+4);
			a.name = str(b, p+8, l);
			p += 8+pad(l);
			l = rd32(b, p+4);
			if(str(b, p, 4) != "DGAN" || l > b.size()-p-8) fail("damaged animation file");
			a.data.assign(b.begin()+p, b.begin()+p+8+l);
			p += 8+l;
			anims.push_back(a);
		}
	}
	Bytes
	save() const
	{
		Bytes b = head;
		set32(b, 16, anims.size());
		for(const Anim &a : anims){
			b.insert(b.end(), { 'N', 'A', 'M', 'E' });
			put32(b, a.name.size()+1);
			size_t p = b.size();
			b.insert(b.end(), a.name.begin(), a.name.end());
			b.resize(p+pad(a.name.size()+1));
			b.insert(b.end(), a.data.begin(), a.data.end());
		}
		set32(b, 4, b.size()-8);
		return b;
	}
	const Anim*
	find(const std::string &n) const
	{
		for(const Anim &a : anims) if(lower(a.name) == n) return &a;
		return nullptr;
	}
};

enum Way { SAME, LEFT, RIGHT, BACK };

static Bytes
turnAnim(const Bytes &src, Way way, float slower)
{
	Bytes d = src;
	size_t p = 8+8+AnimFile::pad(rd32(d, 12));	// first CPAN
	int nodes = rd32(d, 16);
	bool moved = false;
	auto each = [&](std::function<void(size_t, int, int, bool)> f){
		size_t q = p;
		for(int i = 0; i < nodes; i++){
			if(str(d, q, 4) != "CPAN") fail("damaged animation");
			size_t next = q+8+rd32(d, q+4), a = q+8;
			int frames = rd32(d, a+36);
			size_t k = a+8+AnimFile::pad(rd32(d, a+4));
			if(frames > 0 && k+8 < next){
				std::string t = str(d, k, 4);
				int size = t == "KRTS" ? 44 : t == "KRT0" ? 32 : t == "KR00" ? 20 : 0;
				if(size == 0 || k+8+(size_t)size*frames > d.size()) fail("damaged animation");
				f(k+8, size, frames, size > 20);
			}
			q = next;
		}
	};
	each([&](size_t k, int size, int frames, bool translation){
		if(way == BACK){
			Bytes o(d.begin()+k, d.begin()+k+size*frames);
			float end = rdf(o, size*(frames-1)+size-4);
			for(int i = 0; i < frames; i++){
				memcpy(&d[k+i*size], &o[(frames-1-i)*size], size);
				setf(d, k+i*size+size-4, end - rdf(o, (frames-1-i)*size+size-4));
			}
		}
		if(slower != 1.0f)
			for(int i = 0; i < frames; i++) setf(d, k+i*size+size-4, rdf(d, k+i*size+size-4)*slower);
		if(!translation || moved) return;
		moved = true;	// the first one is the root, which carries the movement
		float y0 = rdf(d, k+20);
		float yn = rdf(d, k+size*(frames-1)+20);
		if(frames > 1 && fabsf(yn-y0) > 0.05f)
			for(int i = 0; i < frames; i++){
				size_t v = k+i*size+16;
				float x = rdf(d, v), y = rdf(d, v+4);
				if(way == BACK) setf(d, v+4, y-y0);	// starts where the others do
				else if(way == LEFT){ setf(d, v, x-(y-y0)); setf(d, v+4, y0); }
				else if(way == RIGHT){ setf(d, v, x+(y-y0)); setf(d, v+4, y0); }
			}
	});
	return d;
}

static int
addAnims(AnimFile &f, const AnimFile &from, const std::vector<std::vector<std::string>> &list)
{
	int n = 0;
	for(auto &l : list){
		if(f.find(l[0])) continue;
		const Anim *a = nullptr;
		for(size_t i = 1; i < l.size() && !a; i++) if((a = f.find(l[i])) == nullptr) a = from.find(l[i]);
		if(!a) fail("the disc lacks the animation " + l[1]);
		auto ends = [&](const char *e) { return l[0].size() > strlen(e) && l[0].compare(l[0].size()-strlen(e), std::string::npos, e) == 0; };
		Way way = ends("_left") ? LEFT : ends("_right") ? RIGHT : ends("_back") ? BACK : SAME;
		// as fast as on the PC: running sideways is slower than forwards, walking faster
		bool run = l[0].compare(0, 4, "run_") == 0, walk = l[1] == "walk_player";
		Bytes d = way == SAME ? a->data : turnAnim(a->data, way, run ? 1.45f : walk ? 0.5f : 1.0f);
		f.anims.push_back({ l[0], d });
		n++;
	}
	return n;
}

static void
makeAnims(const fs::path &out)
{
	AnimFile ped(readFile(out/"anim/ped.ifp"));
	std::vector<std::vector<std::string>> list;
	for(const char *way : { "_left", "_right", "_back" }){
		std::string w = way;
		list.push_back({ "walk"+w, "walk_player" });
		list.push_back({ "run"+w, "run_player" });
		list.push_back({ "walk_start"+w, "walk_start" });
		for(const char *weapon : { "rocket", "csaw" }){
			std::string g = weapon;
			list.push_back({ "walk_"+g+w, "walk_"+g });
			list.push_back({ "run_"+g+w, "run_"+g });
			list.push_back({ "walkst_"+g+w, "walk_start_"+g });
		}
	}
	int n = addAnims(ped, ped, list);
	writeFile(out/"anim/ped.ifp", ped.save());

	// people on the beach lie down and get up on the PC; it is in the big archive
	Bytes dir = readFile(out/"models/gta3.dir");
	fs::path img = out/"models/gta3.img";
	for(size_t e = 0; e+32 <= dir.size(); e += 32){
		if(lower(str(dir, e+8, 24)) != "sunbathe.ifp") continue;
		Bytes b((size_t)rd32(dir, e+4)*2048);
		std::fstream f(img, std::ios::binary | std::ios::in | std::ios::out);
		f.seekg((uint64_t)rd32(dir, e)*2048);
		f.read((char*)b.data(), b.size());
		if(!f) fail("damaged gta3.img");
		AnimFile sun(b);
		int m = addAnims(sun, ped, { { "batherdown", "bather" }, { "batherup", "getup" }, { "batherscape", "getup" } });
		if(m){
			Bytes s = sun.save();
			s.resize((s.size()+2047)/2048*2048);
			f.seekp(0, std::ios::end);
			uint64_t end = f.tellp();
			f.write((char*)s.data(), s.size());
			f.close();
			if(!f) fail("can't write gta3.img");
			set32(dir, e, end/2048);
			set32(dir, e+4, s.size()/2048);
			writeFile(out/"models/gta3.dir", dir);
			n += m;
		}
		break;
	}
	printf("  %d movements made that only the PC version has\n", n);
}

/*
 * Textures that only the PC version has
 */

struct Txd
{
	Bytes b;
	struct Tex { std::string name; size_t pos, size; };
	std::vector<Tex> tex;
	size_t end;	// behind the last texture

	Txd(const Bytes &data) : b(data)
	{
		if(rd32(b, 0) != 0x16) fail("unknown texture file");
		size_t p = 12, e = std::min(b.size(), (size_t)12+rd32(b, 4));
		end = 12+12+rd32(b, 16);
		while(p+12 <= e){
			uint32_t t = rd32(b, p), s = rd32(b, p+4);
			if(s > e-p-12) break;
			if(t == 0x15){
				bool ps2 = str(b, p+24, 4) == "PS2";
				size_t name = ps2 ? p+24+8+12 : p+24+8;
				tex.push_back({ lower(str(b, name, 32)), p, 12+(size_t)s });
				end = p+12+s;
			}
			p += 12+s;
		}
	}
	bool has(const std::string &n) { return std::any_of(tex.begin(), tex.end(), [&](const Tex &t) { return t.name == n; }); }
	void
	add(const std::string &n, const Bytes &chunk)
	{
		b.insert(b.begin()+end, chunk.begin(), chunk.end());
		tex.push_back({ n, end, chunk.size() });
		end += chunk.size();
		set32(b, 4, rd32(b, 4)+chunk.size());
		size_t cnt = 24;	// 16 bit
		int v = (b[cnt] | b[cnt+1]<<8)+1;
		b[cnt] = v; b[cnt+1] = v>>8;
	}
	// alpha: how much of the pixel is covered, 0-1. A dark outline makes it readable
	void
	draw(const std::string &n, int size, uint32_t rgb, std::function<float(float, float)> inside)
	{
		if(has(n)) return;
		Bytes d;
		const uint32_t ver = rd32(b, 8);
		put32(d, 8);	// D3D8
		put32(d, 0x1106);
		Bytes name(64);
		memcpy(name.data(), n.c_str(), std::min<size_t>(n.size(), 31));
		d.insert(d.end(), name.begin(), name.end());
		put32(d, 0x0500);	// 8888
		put32(d, 1);
		put32(d, size | size<<16);
		d.push_back(32); d.push_back(1); d.push_back(4); d.push_back(0);
		put32(d, size*size*4);
		for(int y = 0; y < size; y++)
			for(int x = 0; x < size; x++){
				float a = 0, o = 0;
				for(int j = 0; j < 4; j++) for(int i = 0; i < 4; i++){
					float u = (x+(i+.5f)/4)/size, v = (y+(j+.5f)/4)/size;
					float in = inside(u, v);
					a += in/16;
					float r = .045f;
					o += std::max({ in, inside(u-r, v), inside(u+r, v), inside(u, v-r), inside(u, v+r), inside(u-r, v-r), inside(u+r, v+r), inside(u+r, v-r), inside(u-r, v+r) })/16;
				}
				float c = o > 0 ? a/o : 0;
				d.push_back((rgb&255)*c); d.push_back((rgb>>8&255)*c); d.push_back((rgb>>16&255)*c); d.push_back(255*o);
			}
		Bytes t;
		put32(t, 0x15); put32(t, 12+d.size()+12); put32(t, ver);
		put32(t, 1); put32(t, d.size()); put32(t, ver);
		t.insert(t.end(), d.begin(), d.end());
		put32(t, 3); put32(t, 0); put32(t, ver);
		add(n, t);
	}
};

static void
makeTextures(const fs::path &out, const fs::path &gamefiles)
{
	auto poly = [](std::vector<std::pair<float,float>> p){
		return [p](float x, float y) -> float {
			bool in = false;
			for(size_t i = 0, j = p.size()-1; i < p.size(); j = i++)
				if((p[i].second > y) != (p[j].second > y) &&
				   x < (p[j].first-p[i].first)*(y-p[i].second)/(p[j].second-p[i].second)+p[i].first)
					in = !in;
			return in;
		};
	};
	Txd f1(readFile(out/"models/fronten1.txd")), f2(readFile(out/"models/fronten2.txd"));
	f1.draw("mouse", 64, 0xffffff, poly({ {.06f,.06f}, {.06f,.80f}, {.24f,.64f}, {.36f,.92f}, {.49f,.86f}, {.37f,.59f}, {.60f,.57f} }));
	auto up = poly({ {.5f,.15f}, {.9f,.82f}, {.1f,.82f} }), down = poly({ {.5f,.85f}, {.9f,.18f}, {.1f,.18f} });
	f2.draw("upon", 32, 0xffb0e0, up);
	f2.draw("upoff", 32, 0xb06090, up);
	f2.draw("downon", 32, 0xffb0e0, down);
	f2.draw("downoff", 32, 0xb06090, down);
	f2.draw("mp3", 64, 0xffb0e0, [](float x, float y) -> float {	// a note
		auto dot = [&](float cx, float cy) { return hypotf((x-cx)/1.25f, y-cy) < .10f; };
		return dot(.28f, .76f) || dot(.68f, .68f) || (x > .34f && x < .405f && y > .22f && y < .76f) ||
			(x > .74f && x < .805f && y > .14f && y < .68f) || (x > .34f && x < .805f && fabsf(y-(.27f-(x-.34f)*.17f)) < .06f);
	});
	writeFile(out/"models/fronten1.txd", f1.b);
	writeFile(out/"models/fronten2.txd", f2.b);

	Txd part(readFile(out/"models/particle.txd")), own(readFile(gamefiles/"models/particle.txd"));
	for(auto &t : own.tex)
		if(!part.has(t.name)) part.add(t.name, Bytes(own.b.begin()+t.pos, own.b.begin()+t.pos+t.size));
	writeFile(out/"models/particle.txd", part.b);
}

/*
 * The font of the PS2 version has the buttons of its controller where the game expects
 * other characters, and the star of the wanted level elsewhere
 */

struct Glyph { uint8_t a[40][32]; };	// alpha, 0-128

struct Font	// a 512x512 texture with 16 colours, swizzled for the PS2
{
	Bytes &b;
	size_t px, pal;

	Font(Bytes &b, size_t chunk, size_t size) : b(b)
	{
		size_t p = chunk+12, end = chunk+size;
		px = 0;
		p += 12+rd32(b, p+4);	// PS2, filter
		p += 12+rd32(b, p+4);	// name
		p += 12+rd32(b, p+4);	// mask
		p += 12;
		if(p+76+12+131152+176 > end || rd32(b, p+12) != 512 || rd32(b, p+16) != 512 || rd32(b, p+20) != 4) return;
		p += 12+rd32(b, p+4);
		if(rd32(b, p+4) != 131152+176) return;
		px = p+12+80;
		pal = p+12+131152+80;
	}
	size_t
	nibble(int x, int y)
	{
		auto bit = [](int v, int n) { return v>>n & 1; };
		x ^= (bit(y, 1)^bit(y, 2))<<2;
		int nx = (x&7) | (x>>1 & ~7), ny = (y&1) | (y>>1 & ~1);
		size_t s = bit(y, 1) | bit(x, 3)<<1 | nx<<2 | (size_t)ny<<10;
		return ((y & ~3)<<9) + (s & 2047);
	}
	int
	get(int x, int y)
	{
		size_t n = nibble(x, y);
		return b[pal + 4*(b[px+n/2]>>(n&1)*4 & 15) + 3];
	}
	void
	set(int x, int y, int a)
	{
		size_t n = nibble(x, y);
		int best = 0;
		for(int i = 1; i < 16; i++)
			if(abs(b[pal+4*i+3]-a) < abs(b[pal+4*best+3]-a)) best = i;
		uint8_t &c = b[px+n/2];
		c = n&1 ? (c&15) | best<<4 : (c&0xf0) | best;
	}
	Glyph
	read(char c)
	{
		Glyph g;
		for(int y = 0; y < 40; y++) for(int x = 0; x < 32; x++) g.a[y][x] = get((c-32)%16*32+x, (c-32)/16*40+y);
		return g;
	}
	void
	write(char c, const Glyph &g)
	{
		for(int y = 0; y < 40; y++) for(int x = 0; x < 32; x++) set((c-32)%16*32+x, (c-32)/16*40+y, g.a[y][x]);
	}
};

static Glyph
moved(const Glyph &g, int dx, int dy)
{
	Glyph r = {};
	for(int y = 0; y < 40; y++) for(int x = 0; x < 32; x++)
		if(y-dy >= 0 && y-dy < 40 && x-dx >= 0 && x-dx < 32) r.a[y][x] = g.a[y-dy][x-dx];
	return r;
}

static Glyph
both(Glyph a, const Glyph &b)
{
	for(int y = 0; y < 40; y++) for(int x = 0; x < 32; x++) a.a[y][x] = std::max(a.a[y][x], b.a[y][x]);
	return a;
}

static Glyph
mirrored(const Glyph &g)
{
	int l = 32, h = -1;
	for(int y = 0; y < 40; y++) for(int x = 0; x < 32; x++) if(g.a[y][x] > 16){ l = std::min(l, x); h = std::max(h, x); }
	Glyph r = {};
	for(int y = 0; y < 40; y++) for(int x = l; x <= h; x++) r.a[y][x] = g.a[y][l+h-x];
	return r;
}

struct Line { float x0, y0, x1, y1; };
static Glyph
lines(const std::vector<Line> &list, float thick)
{
	Glyph g = {};
	for(int y = 0; y < 40; y++) for(int x = 0; x < 32; x++)
		for(const Line &l : list){
			float dx = l.x1-l.x0, dy = l.y1-l.y0, px = x+.5f-l.x0, py = y+.5f-l.y0;
			float t = std::max(0.0f, std::min(1.0f, (px*dx+py*dy)/(dx*dx+dy*dy)));
			float d = hypotf(px-t*dx, py-t*dy);
			g.a[y][x] = std::max<int>(g.a[y][x], 128*std::max(0.0f, std::min(1.0f, thick/2+.5f-d)));
		}
	return g;
}

static void
arrangeFont(const fs::path &out)
{
	Txd txd(readFile(out/"models/fonts.txd"));
	for(auto &t : txd.tex){
		if(t.name != "font1") continue;
		Font f(txd.b, t.pos, t.size);
		if(f.px == 0) break;
		Glyph shield = f.read('['), star = f.read(']'), quote = f.read('\''), minus = f.read('-'), comma = f.read(','), dots = f.read(':');
		Glyph open = f.read('('), close = f.read(')'), slash = mirrored(f.read('\\'));
		f.write('<', shield);
		f.write('>', star);
		f.write('[', open);
		f.write(']', close);
		f.write('/', slash);
		f.write('"', both(quote, moved(quote, 7, 0)));
		f.write('=', both(moved(minus, 0, -4), moved(minus, 0, 4)));
		int top = 40, split = 0;	// the upper dot, with a comma below it
		for(int y = 0; y < 40; y++) for(int x = 0; x < 32; x++) if(dots.a[y][x] > 16) top = std::min(top, y);
		for(split = top; split < 40; split++){
			bool empty = true;
			for(int x = 0; x < 32; x++) empty &= dots.a[split][x] <= 16;
			if(empty) break;
		}
		for(int y = split; y < 40; y++) for(int x = 0; x < 32; x++) dots.a[y][x] = 0;
		f.write(';', both(dots, comma));
		f.write('#', lines({ { 9, 10, 6, 28 }, { 16, 10, 13, 28 }, { 4, 16, 19, 16 }, { 3, 23, 18, 23 } }, 2.5f));
		f.write('*', lines({ { 9, 9, 9, 19 }, { 4.7f, 11.5f, 13.3f, 16.5f }, { 4.7f, 16.5f, 13.3f, 11.5f } }, 2.5f));
		f.write('|', lines({ { 5, 9, 5, 31 } }, 3));
		writeFile(out/"models/fonts.txd", txd.b);
		return;
	}
	printf("  Note: unknown font, some symbols will look wrong\n");
}

static bool started;

static void
run(const fs::path &iso, const fs::path &out, const fs::path &gamefiles)
{
	if(!fs::is_directory(gamefiles/"TEXT")) fail("reVC's gamefiles folder isn't at " + gamefiles.string() + ", give it as the third argument");
	if(fs::exists(out) && !fs::is_empty(out)) fail(out.string() + " isn't empty, please name a new folder");
	Disc disc(iso);
	for(const char *n : { "models/gta3.img", "models/gta3.dir", "data/main.scm", "anim/ped.ifp", "anim/cuts.img", "audio/music/wild.vb" })
		if(!disc.has(n)) fail(std::string("this isn't the PS2 version of Vice City, there is no ") + n);
	if(!disc.has("slus_205.52")) printf("Note: only the American version (SLUS-20552) was tested\n");

	uint64_t need = 0;
	auto wanted = [](const std::string &n) {
		for(const char *d : { "anim/", "audio/cutscene/", "audio/music/", "data/", "models/", "text/", "txd/" })
			if(n.compare(0, strlen(d), d) == 0)
				return n.compare(0, 12, "models/gta3_") != 0;	// copies, for speed on the disc
		return false;
	};
	for(auto &f : disc.files) if(wanted(f.first)) need += f.second.size;
	need += 700<<20;	// sounds
	fs::create_directories(out);
	if(fs::space(out).available < need) fail("not enough space, " + std::to_string(need>>20) + " MB are needed");

	started = true;
	printf("Copying files...\n"); fflush(stdout);
	for(auto &e : fs::recursive_directory_iterator(gamefiles)){	// reVC's own ones
		if(!e.is_regular_file()) continue;
		fs::path to = out/lower(e.path().lexically_relative(gamefiles).generic_string());
		fs::create_directories(to.parent_path());
		fs::copy_file(e.path(), to);
	}
	for(auto &f : disc.files){
		if(!wanted(f.first)) continue;
		if(f.first.compare(0, 5, "text/") == 0 && fs::exists(out/f.first)) continue;	// reVC's has the same texts and those of its menus
		disc.extract(f.first, out/f.first);
	}
	printf("Converting sounds...\n"); fflush(stdout);
	convertSounds(disc, out);
	printf("Adding what only the PC version has...\n"); fflush(stdout);
	makeAnims(out);
	makeTextures(out, gamefiles);
	arrangeFont(out);
	for(const char *d : { "mp3", "skins", "userfiles" }) fs::create_directories(out/d);
	const char ini[] = "[PS2]\nGraphics=1\n";
	writeFile(out/"reVC.ini", ini, sizeof(ini)-1);
}

int
main(int argc, char *argv[])
{
#ifdef REVC_GAMEFILES
	const char *gamefiles = REVC_GAMEFILES;
#else
	const char *gamefiles = "gamefiles";
#endif
	if(argc < 3 || argc > 4){
		fprintf(stderr, "Usage: %s DISC.iso NEW_FOLDER [GAMEFILES]\n"
			"Makes a game folder for reVC from your PS2 disc of GTA: Vice City.\n", argv[0]);
		return 2;
	}
	try{
		run(argv[1], argv[2], argc > 3 ? argv[3] : gamefiles);
	}catch(const std::exception &e){
		fprintf(stderr, "Error: %s\n", e.what());
		if(started) fprintf(stderr, "%s is unfinished, delete it before the next try\n", argv[2]);
		return 1;
	}
	printf("Done. Put the reVC executable into %s and start it there.\n", argv[2]);
	return 0;
}
