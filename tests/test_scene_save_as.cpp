// Save as: the new scene is the loaded one (what played as the old scene goes on as the new one).
// clang++ -std=c++17 -O1 -I tests/stub -I src/formsBox -I ../../libs/json/include tests/test_scene_save_as.cpp -o /tmp/test_scene_save_as
// Run with a disposable directory as the only argument.
#include "formsEngine.h"
#include "scrollerCore.h"
#include <cassert>
#include <cstdio>
using namespace forms;
int main(int argc, char** argv){
    assert(argc == 2);
    Engine e; e.rendererFolder = argv[1];
    Scene s; s.name = "ORIGINAL"; s.root = 27; s.bpm = 95; s.layers.resize(2);
    e.scenes[s.name] = s; e.saveScene(s);
    e.manualScene = s.name; e.useSetlist = false;
    e.setlist = {{s.name, 3, false}};
    e.newSession(7);
    e.makeRequest(true);
    auto im = e.lastImage;
    assert(im && im->scene == "ORIGINAL");
    e.onReady(im->id, "test.png", "test.json");
    ScrollerCore scroller; scroller.immediate = true;
    scroller.update(&e.schedule->layers[0], 0, 250, 1000, 100);
    scroller.update(&e.schedule->layers[0], 0, 250, 1000, 100);
    assert(e.schedule->layers[0].header == im);
    // an unsaved edit, then Save as
    e.scenes["ORIGINAL"].root = 31; e.scenes["ORIGINAL"].bpm = 120;
    std::string told;
    e.sceneSavedAs = [&](const std::string& from, const std::string& to){ told = from + ">" + to; for(auto& page : scroller.heldImages()) if(page->scene == from) page->scene = to; };
    assert(e.saveSceneAs("ORIGINAL", "VARIATION").empty());
    assert(told == "ORIGINAL>VARIATION");
    // the stage goes on as the new scene, with the edits
    assert(im->scene == "VARIATION");
    assert(e.sceneAtHeader() && e.sceneAtHeader()->name == "VARIATION" && e.sceneAtHeader()->root == 31);
    assert(e.manualScene == "VARIATION");
    for(auto& pe : e.layer1Plan) assert(pe.scene != "ORIGINAL");
    // the next image asked for is the new scene's
    e.makeRequest(true);
    assert(e.lastImage && e.lastImage->scene == "VARIATION");
    // the original is back to its file; the setlist still names it; both files exist
    assert(e.scenes.at("ORIGINAL").root == 27 && e.scenes.at("ORIGINAL").bpm == 95);
    assert(e.setlist[0].scene == "ORIGINAL");
    assert(readJsonFile(e.scenePath(e.scenes.at("VARIATION"))).at("root") == 31);
    assert(readJsonFile(e.scenePath(e.scenes.at("ORIGINAL"))).at("root") == 27);
    // an existing name is refused and nothing moves
    assert(!e.saveSceneAs("VARIATION", "ORIGINAL").empty() && im->scene == "VARIATION");
    printf("save as: the new scene is the loaded one\n");
    return 0;
}
