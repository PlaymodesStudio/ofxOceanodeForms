//
//  formsEditorScenes.h
//  ofxOceanodeForms — ESPECTRES 2027
//
//  The Scenes tab: scene settings, the layer stack, performance and cell cards.
//  Methods of forms::Editor (declared in formsEditor.h, which includes this file).
//

#pragma once

namespace forms {

inline bool Editor::drawLayerEffectPreset(Scene& scene,int layer){
    if(layer<0 || layer>=(int)scene.layers.size())return false;
    auto& ref=scene.layers[layer].effectPreset;bool changed=false;
    ImGui::PushID(("layerEffect"+scene.name+std::to_string(layer)).c_str());
    if(ImGui::BeginCombo("Effect preset",ref.empty()?"None":ref.c_str())){
        if(ImGui::Selectable("None",ref.empty())){ref.clear();changed=true;}
        for(auto& kv:engine->presets)if(engine->onlyEffects(kv.second)){
            if(ImGui::Selectable(kv.first.c_str(),ref==kv.first)){ref=kv.first;changed=true;}
        }
        ImGui::EndCombo();
    }
    if(ImGui::IsItemHovered())ImGui::SetTooltip("Applied after all this layer's instruments. Saved with this scene.\nTurn on Live edits (top bar) to redraw existing pages when changing it.");
    if(!ref.empty()){
        ImGui::SameLine();if(ImGui::SmallButton("Edit effect")){selPreset=ref;showTab="Instruments";}
    }
    ImGui::PopID();if(changed)dirty.insert(scene.name);return changed;
}

// The scenes, by bank: New / Duplicate / Delete, the bank new scenes go to, the bank shown; click a
// scene to edit it, double-click to play it.
inline void Editor::drawSceneList(){
    float zz = z();
    if(ImGui::Button("New")) newScene();
    ImGui::SameLine();
    if(ImGui::Button("Duplicate") && !selected.empty()){
        std::string n = engine->duplicateScene(selected);
        if(!n.empty()){ selected = n; reload(); }
    }
    ImGui::SameLine();
    if(ImGui::Button("Delete") && !selected.empty()) ImGui::OpenPopup("Delete scene?");
    if(ImGui::BeginPopupModal("Delete scene?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)){
        ImGui::Text("Delete \"%s\"? Its file is removed.", selected.c_str());
        bool inSetlist = false;
        for(auto& e : engine->setlist) if(e.scene == selected) inSetlist = true;
        if(inSetlist) ImGui::TextColored(ImVec4(1, 0.7f, 0.2f, 1), "It is in the setlist: those entries will be skipped.");
        if(ImGui::Button("Delete")){ engine->deleteScene(selected); dirty.erase(selected); selected.clear(); reload(); ImGui::CloseCurrentPopup(); }
        ImGui::SameLine();
        if(ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    // banks: where new scenes go, and which ones the list shows
    auto banks = engine->banks();
    ImGui::SetNextItemWidth(-1);
    if(ImGui::BeginCombo("##newBank", ("New in: " + Engine::bankLabel(engine->currentBank)).c_str())){
        for(auto& b : banks) if(ImGui::Selectable((Engine::bankLabel(b) + "##nb" + b).c_str(), b == engine->currentBank)) engine->currentBank = b;
        ImGui::Separator();
        ImGui::SetNextItemWidth(150 * zz);
        if(ImGui::InputTextWithHint("##bankName", "new bank, Enter", newBankBuf, sizeof(newBankBuf), ImGuiInputTextFlags_EnterReturnsTrue)){
            std::string b = engine->createBank(newBankBuf);
            if(!b.empty()){ engine->currentBank = b; newBankBuf[0] = 0; ImGui::CloseCurrentPopup(); }
        }
        ImGui::EndCombo();
    }
    if(ImGui::IsItemHovered()) ImGui::SetTooltip("The bank (a folder under scenes/) that New, Duplicate and the Gallery's Freeze / Promote save into.\nLegacy: the scenes imported from 1920 (scenes/ itself).");
    ImGui::SetNextItemWidth(-1);
    if(ImGui::BeginCombo("##showBank", ("Show: " + (bankFilter == "*" ? std::string("all banks") : Engine::bankLabel(bankFilter))).c_str())){
        if(ImGui::Selectable("all banks", bankFilter == "*")) bankFilter = "*";
        for(auto& b : banks) if(ImGui::Selectable((Engine::bankLabel(b) + "##sb" + b).c_str(), b == bankFilter)) bankFilter = b;
        ImGui::EndCombo();
    }
    ImGui::Separator();
    for(auto& bank : banks){
    if(bankFilter != "*" && bank != bankFilter) continue;
    int inBank = 0; for(auto& [n, sc] : engine->scenes) if(sc.bank == bank) inBank++;
    if(bankFilter == "*") ImGui::SeparatorText((Engine::bankLabel(bank) + "  (" + ofToString(inBank) + ")").c_str());
    for(auto& [name, sc] : engine->scenes){
        if(sc.bank != bank) continue;
        ImVec2 p = ImGui::GetCursorScreenPos();
        const PaletteDef* pd = engine->findPalette(sc.palette);
        std::string label = "      " + name + (dirty.count(name) ? " *" : "");
        if(ImGui::Selectable(label.c_str(), selected == name, ImGuiSelectableFlags_AllowDoubleClick)){
            selected = name;
            if(ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && playScene) playScene(name);   // double-click: play it
        }
        if(ImGui::IsItemHovered()) ImGui::SetTooltip("Click to edit, double-click to play it");
        if(pd){
            auto* dl = ImGui::GetWindowDrawList();
            for(int i = 0; i < 3 && i < (int)pd->colors.size(); i++)
                dl->AddRectFilled(ImVec2(p.x + i * 6 * zz, p.y + 3 * zz), ImVec2(p.x + i * 6 * zz + 5 * zz, p.y + 13 * zz), hexColor(pd->colors[i]));
        }
    }
    }
}

// The edited scene's own controls, on the "Editing" line: Save / Revert, and a "scene" menu with
// rename, bank, play, a preview render. False when the scene was renamed (drawn again next frame).
inline bool Editor::drawSceneHeader(Scene& s){
    float zz = z();
    bool isDirty = dirty.count(s.name) > 0;
    ImGui::SameLine(0, 14 * zz);
    if(isDirty) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.45f, 0.1f, 1));
    if(ImGui::Button(isDirty ? "Save *" : "Save")){ engine->saveScene(s); dirty.erase(s.name); }
    if(isDirty) ImGui::PopStyleColor();
    if(ImGui::IsItemHovered()) ImGui::SetTooltip("Keep this scene's edits in its file");
    ImGui::SameLine(0, 4 * zz);
    bool savedAs = false;
    if(ImGui::Button("Save as...")){
        std::string n = s.name + " copy";
        for(int i = 2; engine->scenes.count(n); i++) n = s.name + " copy " + std::to_string(i);
        strncpy(saveAsBuf, n.c_str(), sizeof(saveAsBuf)); saveAsBuf[sizeof(saveAsBuf) - 1] = 0;
        saveAsError.clear();
        ImGui::OpenPopup("##sceneSaveAs");
    }
    if(ImGui::IsItemHovered()) ImGui::SetTooltip("Save this scene, with its edits, under a new name. The new scene is the one loaded from then on:\nit is the one edited here and, if this scene was playing, the one that goes on playing.\nThe original keeps its last saved version.");
    if(ImGui::BeginPopup("##sceneSaveAs")){
        ImGui::TextUnformatted("New scene name (Enter to save)");
        if(ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(260 * zz);
        bool go = ImGui::InputText("##saveAsName", saveAsBuf, sizeof(saveAsBuf), ImGuiInputTextFlags_EnterReturnsTrue);
        go |= ImGui::Button("Save");
        ImGui::SameLine();
        if(ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        if(go){
            std::string old = s.name, nn = saveAsBuf;
            saveAsError = engine->saveSceneAs(old, nn);
            if(saveAsError.empty()){ dirty.erase(old); selected = nn; savedAs = true; ImGui::CloseCurrentPopup(); }
        }
        if(!saveAsError.empty()) ImGui::TextColored(ImVec4(1, 0.5f, 0.3f, 1), "%s", saveAsError.c_str());
        ImGui::EndPopup();
    }
    if(savedAs) return false;   // the selection moved to the new scene: drawn again next frame
    ImGui::SameLine(0, 4 * zz);
    ImGui::BeginDisabled(!isDirty);
    if(ImGui::Button("Revert")){ engine->reloadScene(s.name); dirty.erase(s.name); }
    ImGui::EndDisabled();
    ImGui::SameLine(0, 4 * zz);
    if(ImGui::Button("scene...")) ImGui::OpenPopup("##sceneMenu");
    if(ImGui::IsItemHovered()) ImGui::SetTooltip("Rename, bank, play this scene, render a preview, hide the output view");
    bool renamed = false;
    if(ImGui::BeginPopup("##sceneMenu")){
        char nameBuf[128];
        strncpy(nameBuf, s.name.c_str(), sizeof(nameBuf)); nameBuf[sizeof(nameBuf) - 1] = 0;
        ImGui::SetNextItemWidth(220 * zz);
        if(ImGui::InputText("name", nameBuf, sizeof(nameBuf), ImGuiInputTextFlags_EnterReturnsTrue)){
            std::string old = s.name, nn = nameBuf;
            if(engine->renameScene(old, nn)){ dirty.erase(old); selected = nn; renamed = true; ImGui::CloseCurrentPopup(); }
        }
        if(ImGui::IsItemHovered()) ImGui::SetTooltip("Rename: type and press Enter");
        if(!renamed){
            ImGui::SetNextItemWidth(220 * zz);
            if(ImGui::BeginCombo("bank", Engine::bankLabel(s.bank).c_str())){
                for(auto& b : engine->banks()) if(ImGui::Selectable((Engine::bankLabel(b) + "##mv" + b).c_str(), b == s.bank)){
                    if(dirty.count(s.name)){ engine->saveScene(s); dirty.erase(s.name); }
                    engine->moveSceneToBank(s.name, b);
                }
                ImGui::EndCombo();
            }
            if(ImGui::IsItemHovered()) ImGui::SetTooltip("The bank this scene's file is in: pick another to move it there");
            ImGui::Separator();
            if(playScene && ImGui::MenuItem("Play this scene")) playScene(s.name);
            if(ImGui::IsItemHovered()) ImGui::SetTooltip("Turn the setlist off and play this scene from the next image");
            if(ImGui::MenuItem("Render a preview image")) renderScene(s.name);
            if(ImGui::IsItemHovered()) ImGui::SetTooltip("Render one image of this scene now (unsaved edits included); it scrolls in next. The setlist doesn't move.");
            ImGui::Separator();
            if(ImGui::MenuItem(stageShowOutput ? "Hide the left column (every scene, transport)" : "Show the left column (every scene, transport)")) stageShowOutput = !stageShowOutput;
            if(s.snapshot >= 0) ImGui::TextDisabled("from 1920 Director slot %d", s.snapshot);
        }
        ImGui::EndPopup();
    }
    return !renamed;
}

// The layers of the scene, one card per layer (top of the stack first) and nothing else: the card holds
// every layer setting. Line 1: select (click; drag to reorder; right-click menu), volume, order
// arrows, mute / solo, remove. Line 2: bars, repeat, offset, phrase, blend, kick. Folded: Cover, and
// Effects (blur, trail, mask: the layer's effects on every scene, saved with the patch).
// The lines wrap to the card's width. compact: no folds and no "+ layer".
inline bool Editor::drawLayerStack(Scene& s, bool compact){
    float zz = z();
    bool changed = false;
    if(s.layers.empty()) return false;
    sceneLayer = ofClamp(sceneLayer, 0, (int)s.layers.size() - 1);
    const ImGuiStyle& st = ImGui::GetStyle();
    ImGui::TextColored(ImVec4(0.55f, 0.85f, 1.0f, 1), "LAYERS");
    ImGui::SameLine();
    ImGui::TextDisabled("top of the stack first; layer 1 sets the clock; click a card: its instruments");
    std::vector<int> order = stackOrder(s.layers);           // bottom .. top
    int moveUp = -1, moveDown = -1, dragFrom = -1, dragTo = -1, removeAt = -1;
    const bool noKick = std::none_of(s.layers.begin(), s.layers.end(), [](const LayerDef& x){ return x.kick; });
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8 * zz, 6 * zz));
    for(int r = (int)order.size() - 1; r >= 0; r--){
        int i = order[r];
        LayerDef& L = s.layers[i];
        ImGui::PushID(i);
        bool sel = sceneLayer == i;
        ImGui::PushStyleColor(ImGuiCol_ChildBg, sel ? ImVec4(0.10f, 0.22f, 0.30f, 1) : ImVec4(0.08f, 0.13f, 0.17f, 1));
        ImGui::PushStyleColor(ImGuiCol_Border, sel ? ImVec4(0.30f, 0.70f, 0.90f, 1) : ImVec4(0.20f, 0.36f, 0.46f, 1));
        ImGui::BeginChild("##layerCard", ImVec2(0, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
        // the controls flow: the next one stays on the line while it fits in the card
        const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
        auto flow = [&](float w){ if(ImGui::GetItemRectMax().x + st.ItemSpacing.x + w <= right) ImGui::SameLine(); };
        auto labelled = [&](const char* label, float field){ return field + st.ItemInnerSpacing.x + ImGui::CalcTextSize(label, nullptr, true).x; };
        const float frameH = ImGui::GetFrameHeight();

        // ---- line 1: select, volume, order, mute / solo, remove
        ImGui::PushStyleColor(ImGuiCol_Button, sel ? ImVec4(0.20f, 0.55f, 0.75f, 1) : ImVec4(0.14f, 0.20f, 0.25f, 1));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, sel ? ImVec4(0.25f, 0.62f, 0.82f, 1) : ImVec4(0.20f, 0.30f, 0.38f, 1));
        std::string lab = "Layer " + ofToString(i + 1) + (L.kick || (i == 0 && noKick) ? "  [kick]" : "");
        if(ImGui::Button(lab.c_str())) sceneLayer = i;
        ImGui::PopStyleColor(2);
        if(ImGui::IsItemHovered()) ImGui::SetTooltip("Click: this layer's instruments at the right. Drag: its place in the stack. Right-click: menu.");
        // the same gestures as every list: drag to reorder, right-click for the menu
        if(ImGui::BeginDragDropSource()){
            ImGui::SetDragDropPayload("FORMS_LAYER_ORDER", &r, sizeof r);
            ImGui::Text("Move layer %d in the stack", i + 1);
            ImGui::EndDragDropSource();
        }
        if(ImGui::BeginDragDropTarget()){
            if(const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("FORMS_LAYER_ORDER")){ dragFrom = *(const int*)pl->Data; dragTo = r; }
            ImGui::EndDragDropTarget();
        }
        if(ImGui::BeginPopupContextItem("##layerMenu")){
            ImGui::TextDisabled("Layer %d", i + 1);
            ImGui::Separator();
            if(layerMS && toggleLayerMS){
                int ms = layerMS(i);
                if(ImGui::MenuItem("Mute", nullptr, (ms & 1) != 0)) toggleLayerMS(i, 0);
                if(ImGui::MenuItem("Solo", nullptr, (ms & 2) != 0)) toggleLayerMS(i, 1);
                ImGui::Separator();
            }
            if(ImGui::MenuItem("Move up in the stack", nullptr, false, r < (int)order.size() - 1)) moveUp = r;
            if(ImGui::MenuItem("Move down in the stack", nullptr, false, r > 0)) moveDown = r;
            if(ImGui::MenuItem("Kick detection reads this layer", nullptr, L.kick)){
                bool on = !L.kick;
                for(auto& x : s.layers) x.kick = false;
                L.kick = on;
                changed = true;
            }
            ImGui::EndPopup();
        }
        flow(120 * zz);
        ImGui::SetNextItemWidth(120 * zz);
        if(ImGui::SliderFloat("##op", &L.gain, 0, 2, "volume %.2f")) changed = true;
        flow(2 * frameH + 2);
        ImGui::BeginDisabled(r == (int)order.size() - 1);
        if(ImGui::ArrowButton("##up", ImGuiDir_Up)) moveUp = r;
        ImGui::EndDisabled();
        if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Move up in the stack (drawn over the layers below)");
        ImGui::SameLine(0, 2);
        ImGui::BeginDisabled(r == 0);
        if(ImGui::ArrowButton("##down", ImGuiDir_Down)) moveDown = r;
        ImGui::EndDisabled();
        if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Move down in the stack");
        if(layerMS && toggleLayerMS){
            // mute / solo: performance state (not the scene's, not saved), seen and heard at once
            int ms = layerMS(i);
            flow(ImGui::CalcTextSize("MS").x + 4 * st.FramePadding.x + 2);
            if(msButton("M", ms & 1, false, "Mute this layer: hidden and silent (it keeps scrolling); not saved")) toggleLayerMS(i, 0);
            ImGui::SameLine(0, 2);
            if(msButton("S", ms & 2, true, "Solo: only the soloed layers are seen and heard; not saved")) toggleLayerMS(i, 1);
        }
        {   // blend and kick: on this line, right after mute / solo
            const char* blends[] = {"lighten", "add", "normal"};
            int bi = L.blend == "add" ? 1 : L.blend == "normal" ? 2 : 0;
            ImGui::SameLine();
            ImGui::SetNextItemWidth(72 * zz);
            if(ImGui::Combo("##blend", &bi, blends, 3)){ L.blend = blends[bi]; changed = true; }
            if(ImGui::IsItemHovered()) ImGui::SetTooltip("Blend: how it combines with the layers below it:\nlighten = the brighter of both, add = the sum, normal = over them (by its alpha)");
            ImGui::SameLine();
            if(ImGui::Checkbox("kick", &L.kick)){
                if(L.kick) for(int k = 0; k < (int)s.layers.size(); k++) if(k != i) s.layers[k].kick = false;
                changed = true;
            }
            if(ImGui::IsItemHovered()) ImGui::SetTooltip("Kick detection (the Kick output) reads this layer. None ticked: layer 1.");
        }
        {   // remove, at the right end of the line when it fits (layer 1 stays: it sets the clock)
            float rw = ImGui::CalcTextSize("remove").x + 2 * st.FramePadding.x;
            if(ImGui::GetItemRectMax().x + st.ItemSpacing.x + rw <= right){
                ImGui::SameLine();
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, ImGui::GetContentRegionAvail().x - rw));
            }
            ImGui::BeginDisabled(i == 0);
            if(ImGui::SmallButton("remove")) removeAt = i;
            ImGui::EndDisabled();
            if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip(i == 0 ? "Layer 1 sets the clock: it cannot be removed" : "Remove this layer from the scene");
        }

        // ---- line 2: bars, repeat, offset, phrase, blend, kick
        ImGui::SetNextItemWidth(44 * zz);
        {
            double b = L.bars;
            // the node's Bar Multiplier: the field keeps the length as written, the tooltip says what plays
            std::string multNote = (engine->barMult == 1 && engine->barAdd == 0) ? std::string() : "\nBar Multiplier x" + barsText(engine->barMult) + ", Bar Add " + std::to_string(engine->barAdd) + ": plays as " + barsText(engine->layerBars(L)) + " bars.";
            // +/-: whole bars from 1 up, halves below 1 (1, 0.5, 0.25 ...); any multiple of 1/16 can be typed
            if(ImGui::InputDouble("bars", &b, 0, 0, "%g")){ L.bars = std::min(64.0, quantBars(b)); changed = true; }
            if(ImGui::IsItemHovered()) ImGui::SetTooltip("Bars per image: more bars scroll more slowly; a fraction is shorter than a bar\n(0.5 = two beats, 0.25 = one beat; steps of 1/16 bar). %.2f s per image at speed 1.\n"
                                                         "Short pages need many renders: with Repeat they keep up.%s", engine->layerBars(L) * 4 * 60.0f / std::max(1.0, s.bpm), multNote.c_str());
            ImGui::SameLine(0, 2);
            if(ImGui::SmallButton("-##bars")){ L.bars = L.bars > 1 ? std::max(1.0, std::ceil(L.bars) - 1) : std::max(1.0 / kBarGrid, quantBars(L.bars / 2)); changed = true; }
            ImGui::SameLine(0, 2);
            if(ImGui::SmallButton("+##bars")){ L.bars = L.bars < 1 ? std::min(1.0, quantBars(L.bars * 2)) : std::min(64.0, std::floor(L.bars) + 1); changed = true; }
        }
        flow(labelled("repeat", 78 * zz));
        ImGui::SetNextItemWidth(78 * zz);
        if(ImGui::InputInt("repeat", &L.repeat)){ L.repeat = ofClamp(L.repeat, 1, 16); changed = true; }
        if(ImGui::IsItemHovered()) ImGui::SetTooltip("Each image (page) plays this many times in a row, then a new one comes (rendered while it repeats).\n"
                                                     "1: a new image every time. On layer 1 the harmony repeats with it, so the other layers follow its chords.\n"
                                                     "Takes effect from the next image asked for. %.1f s per new image at speed 1.", engine->layerBars(L) * L.repeat * 4 * 60.0f / std::max(1.0, s.bpm));
        {   // beat offset: this layer against the others, in beats (fractions allowed), live
            bool first = i == 0;
            flow(labelled("offset", 50 * zz));
            ImGui::BeginDisabled(first);
            ImGui::SetNextItemWidth(50 * zz);
            float off = first ? 0.0f : L.beatOffset;
            if(ImGui::DragFloat("offset", &off, 0.01f, -64.0f, 64.0f, "%.2f") && !first){ L.beatOffset = off; changed = true; }
            if(ImGui::IsItemClicked(ImGuiMouseButton_Right) && !first && L.beatOffset != 0){ L.beatOffset = 0; changed = true; }
            ImGui::EndDisabled();
            if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip(first ? "Beat offset. Layer 1 is the time reference (the clock follows it): offset the other layers against it."
                                        : "Beat offset: shifts this layer in time, in beats: positive plays it later, negative earlier (0.25 = a sixteenth, 1 = a beat, 4 = a bar).\nActs at once; drag, Ctrl-click to type, right-click for 0. Saved with the scene.\nIts kick detection and sound shift with it; its chords are still the ones of the bars it was drawn for.");
        }
        {   // blocking: the black background of this layer's blocking instruments (solo snares, bass gates...)
            flow(labelled("blocking", ImGui::GetFrameHeight()));
            if(ImGui::Checkbox("blocking", &L.blocking)) changed = true;
            if(ImGui::IsItemHovered()) ImGui::SetTooltip("Blocking instruments (blocking snares, coin snares, trance bass gates...) draw a black background\n"
                                                         "under their figures: it blanks the rest of their image and covers the layers below, like a solo.\n"
                                                         "Off: no instrument of this layer does that; their figures are drawn over everything else.\n"
                                                         "On: each instrument follows its own \"blocking\" option. Takes effect from the next image.");
        }
        flow(labelled("phrase", 44 * zz));
        ImGui::SetNextItemWidth(44 * zz);
        {
            double ph = L.phrase;
            if(ImGui::InputDouble("phrase", &ph, 0, 0, ph > 0 ? "%g" : "off")){ L.phrase = ph <= 0 ? 0 : std::min(64.0, quantBars(ph)); changed = true; }
            int n = phraseSlices(L);
            // layers 2 and up play exactly the phrase (a last page that is not whole is cut short); layer 1 whole pages
            const double exact = engine->layerSpan(L, i > 0), whole = engine->layerSpan(L);
            std::string nowText = n <= 1 ? "off (the phrase is not longer than the page)" :
                exact < whole - 1e-9 ? std::to_string(n) + " pages of " + barsText(L.bars) + " bars, the last one cut short = " + barsText(exact) + " bars" :
                std::to_string(n) + " pages of " + barsText(L.bars) + " bars = " + barsText(whole) + " bars";
            if(i == 0 && n > 1 && L.phrase < phraseBars(L) - 1e-9) nowText += " (layer 1 plays whole pages)";
            if(ImGui::IsItemHovered()) ImGui::SetTooltip("Phrase (bars; 0 = off): one render draws the whole phrase and the layer shows it page by page,\n"
                                                         "each page the next part of it, so patterns and long notes run on across short pages\n"
                                                         "(e.g. bars 0.5, phrase 4: one 4-bar drawing shown in 8 pages).\n"
                                                         "Layers 2 and up last exactly the phrase: when it is not a whole number of pages the last page is cut short,\n"
                                                         "so layers of different lengths with the same phrase end it together. Layer 1 rounds up to whole pages.\n"
                                                         "Now: %s. One render every %.1f s at speed 1 (Repeat repeats the whole phrase).\n"
                                                         "Drawn up to 16384 px wide; beyond that the pages are a little softer. Export and Gallery replay show the phrase whole.",
                                                         nowText.c_str(),
                                                         exact * L.repeat * 4 * 60.0f / std::max(1.0, s.bpm));
        }
        if(!compact){
            // ---- folded: cover
            auto cover = formscover::read(L.cover);
            if(ImGui::CollapsingHeader(cover.enabled ? "Cover  (on)###cover" : "Cover###cover")){
                bool edit = ImGui::Checkbox("Cover enabled", &cover.enabled);
                ImGui::TextWrapped("Use this layer's visible shapes to duck other layers. Below follows the visual stack order.");
                ImGui::SetNextItemWidth(140 * zz); edit |= ImGui::SliderFloat("Grow right (px)", &cover.growRight, 0, 32);
                ImGui::SetNextItemWidth(140 * zz); edit |= ImGui::SliderFloat("Grow height (px)", &cover.growHeight, 0, 32);
                ImGui::SetNextItemWidth(140 * zz); edit |= ImGui::SliderFloat("Feather (px)", &cover.feather, 0, 32);
                ImGui::SetNextItemWidth(140 * zz); edit |= ImGui::SliderFloat("Release (beats)", &cover.release, 0, 8);
                ImGui::SetNextItemWidth(140 * zz); edit |= ImGui::SliderFloat("Cover amount", &cover.amount, 0, 1);
                int mode = cover.mode == "black" ? 1 : 0;
                ImGui::SetNextItemWidth(140 * zz);
                if(ImGui::Combo("Cover mode", &mode, "Eraser (transparent)\0Black\0")){ cover.mode = mode ? "black" : "eraser"; edit = true; }
                int target = cover.target == "all" ? 2 : cover.target == "layerBelow" ? 1 : 0;
                ImGui::SetNextItemWidth(140 * zz);
                if(ImGui::Combo("Cover acts on", &target, "All layers below\0Layer immediately below\0All other layers\0")){
                    cover.target = target == 2 ? "all" : target == 1 ? "layerBelow" : "allBelow"; edit = true;
                }
                if(edit){ L.cover = formscover::write(cover); changed = true; }
            }
            // ---- folded: the layer's effects before the sound (blur, trail, Perlin mask): this scene's,
            // saved with it (the Post-processing tab shows the ones of the scene on stage)
            if(ImGui::CollapsingHeader(LayerFxValues::from(L.fx, i).any() ? "Effects (blur, mask, echo, trail, antitrail)  (on)###fx" : "Effects (blur, mask, echo, trail, antitrail)###fx")){
                ImGui::TextDisabled("This scene's layer %d: saved with the scene.", i + 1);
                ImGui::PushItemWidth(-(110 * zz));
                changed |= drawLayerFxScene(L, i);
                ImGui::PopItemWidth();
            }
            // ---- folded: the layer's own sound in this scene (reverb, stereo, EQ, partials)
            if(ImGui::CollapsingHeader(LayerSoundValues::from(L.sound).any() ? "Sound (reverb, EQ, partials)  (set)###lsound" : "Sound (reverb, EQ, partials)###lsound")){
                ImGui::TextDisabled("This scene's layer %d: saved with the scene; heard at once while it plays.", i + 1);
                changed |= drawLayerSoundScene(L, i, perfF(s.performance, "reverbAmt", 0.1119f));
            }
        }
        // a click anywhere on the card selects its layer (its instruments are listed at the right)
        if(ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) sceneLayer = i;
        ImGui::EndChild();
        ImGui::PopStyleColor(2);
        ImGui::PopID();
    }
    ImGui::PopStyleVar();
    if(dragFrom >= 0 && dragTo >= 0 && dragFrom != dragTo && dragFrom < (int)order.size() && dragTo < (int)order.size()){
        int moved = order[dragFrom];
        order.erase(order.begin() + dragFrom);
        order.insert(order.begin() + dragTo, moved);
        for(int k = 0; k < (int)order.size(); k++) s.layers[order[k]].z = k;
        changed = true;
    }
    // reorder: swap stacking positions, then number them 0..n-1
    if(moveUp >= 0 || moveDown >= 0){
        int r = moveUp >= 0 ? moveUp : moveDown, o = moveUp >= 0 ? r + 1 : r - 1;
        std::swap(order[r], order[o]);
        for(int k = 0; k < (int)order.size(); k++) s.layers[order[k]].z = k;
        changed = true;
    }
    // remove: after the cards (they hold references into the layers)
    if(removeAt > 0 && removeAt < (int)s.layers.size()){
        s.layers.erase(s.layers.begin() + removeAt);
        std::vector<int> o2 = stackOrder(s.layers);
        bool anyZ = false; for(auto& x : s.layers) if(x.z >= 0) anyZ = true;
        if(anyZ) for(int k = 0; k < (int)o2.size(); k++) s.layers[o2[k]].z = k;
        if(sceneLayer > removeAt) sceneLayer--;
        else if(sceneLayer == removeAt) sceneLayer = std::max(0, removeAt - 1);
        changed = true;
    }
    if(compact) return changed;
    if(ImGui::Button("+ layer")){
        LayerDef nl; nl.bars = 8; nl.blend = "lighten"; nl.gain = 1; nl.rows = 96;
        nl.groupProb = s.layers[0].groupProb;
        int top = 0; for(auto& x : s.layers) top = std::max(top, x.z >= 0 ? x.z : (int)(&x - &s.layers[0]));
        nl.z = top + 1;
        s.layers.push_back(nl);
        sceneLayer = (int)s.layers.size() - 1;
        changed = true;
    }
    if(ImGui::IsItemHovered()) ImGui::SetTooltip("A transparent layer with its own bars per image (it scrolls at its own speed), instruments, blend and opacity");
    return changed;
}

// One performance setting (a slider, a combo, a list or the kick sample picker); itemWidth 0 = the editor's default
inline bool Editor::drawPerfParam(Scene& s, const PerfParam& p, float itemWidth){
    bool changed = false;
    ImGui::PushID(p.key);
    ImGui::SetNextItemWidth(itemWidth != 0 ? itemWidth : 220 * z());
    json& v = s.performance[p.key];
    if(p.type == 'f'){
        float f = v.is_number() ? v.get<float>() : p.def.get<float>();
        if(ImGui::SliderFloat(p.label, &f, p.min, p.max)){ v = f; changed = true; }
    }else if(p.type == 'i'){
        int i = v.is_number() ? (int)std::lround(v.get<float>()) : p.def.get<int>();
        if(p.key==std::string("kickSynth")){
            if(ImGui::Combo(p.label,&i,"Sample\0Synth\0")){v=i;changed=true;}
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Both sources use the marked kick layer. Enable Kick detect here and Kick on in Output > Sound engine.");
        }else if(ImGui::SliderInt(p.label, &i, (int)p.min, (int)p.max)){ v = i; changed = true; }
    }else if(p.type == 's'){
        // Folder samples retain their legacy names; a browsed sample belongs to this scene.
        std::string cur = v.is_string() ? v.get<std::string>() : std::string();
        std::string label=s.kickSample?s.kickSample->name+" (embedded)":cur.empty()?"(by number)":cur;
        if(browseKickSample){   // leave room for the Browse button after the label, inside the column
            float reserve = ImGui::CalcTextSize("Browse...").x + ImGui::GetStyle().FramePadding.x * 2 + ImGui::GetStyle().ItemSpacing.x;
            float base = itemWidth != 0 ? itemWidth : 220 * z();
            float labelW = ImGui::CalcTextSize(p.label, nullptr, true).x + ImGui::GetStyle().ItemInnerSpacing.x;
            if(base > 0) base = std::min(base, ImGui::GetContentRegionAvail().x - labelW);
            else base = std::min(base, -labelW);   // the label gutter must hold the whole label
            ImGui::SetNextItemWidth(base < 0 ? base - reserve : std::max(60 * z(), base - reserve));
        }
        if(ImGui::BeginCombo(p.label,label.c_str())){
            if(ImGui::Selectable("(by number)",cur.empty()&&!s.kickSample)){v="";s.kickSample.reset();s.performance["kickSynth"]=0;changed=true;}
            for(auto& k:kickNames) if(ImGui::Selectable(k.c_str(),k==cur&&!s.kickSample)){
                if(selectKickSample) changed|=selectKickSample(s,k);
                else {v=k;s.kickSample.reset();changed=true;}
            }
            ImGui::EndCombo();
        }
        if(browseKickSample){
            ImGui::SameLine();
            if(ImGui::Button("Browse...")) changed|=browseKickSample(s);
            if(ImGui::IsItemHovered()) ImGui::SetTooltip("Choose a WAV or AIFF from any folder. Save embeds the audio bytes in this scene.");
            if(!kickSampleError.empty()) ImGui::TextWrapped("%s",kickSampleError.c_str());
        }
    }else{
        std::string txt;
        if(v.is_array()) for(size_t k = 0; k < v.size(); k++) txt += (k ? ", " : "") + ofToString(v[k].get<float>(), 4);
        char buf[256];
        strncpy(buf, txt.c_str(), sizeof(buf)); buf[sizeof(buf) - 1] = 0;
        if(ImGui::InputText(p.label, buf, sizeof(buf), ImGuiInputTextFlags_EnterReturnsTrue)){
            json arr = json::array();
            for(auto& t : ofSplitString(buf, ",", true, true)) if(!t.empty()) arr.push_back(ofClamp(ofToFloat(t), p.min, p.max));
            if(!arr.empty()){ v = arr; changed = true; }
        }
        if(ImGui::IsItemHovered()) ImGui::SetTooltip("Comma-separated values, Enter to apply");
    }
    perfParamMenu(s, p, v, changed);   // right-click on the control
    ImGui::PopID();
    return changed;
}

inline std::string Editor::familyOf(const std::string& m){
    for(auto& [n, f] : engine->methods) if(n == m) return f;
    return m.rfind("fx", 0) == 0 ? "legacy/fx" : "legacy/" + m.substr(0, 1);
}

inline void Editor::drawSceneInstrumentEditor(std::string ref){
    float zz = z();
    if(ref.empty() || !engine->presets.count(ref)){
        ImGui::TextDisabled("Click an instrument thumbnail to edit it here.");
        return;
    }
    // This table follows the scene settings and may start near the viewport's bottom.
    // Give the editor its own height: drawParamTabs fills its parent's remaining space,
    // which otherwise collapses to a few pixels here. The scene scrolls to reveal this
    // panel, and long parameter groups scroll inside their tab as in Instruments.
    ImGui::BeginChild("##sceneInstrumentEditor", ImVec2(0, 0));   // fills its floating window
    // Opened from a scene: the window edits that scene's own version of the instrument. The edits
    // are kept in the scene (Scene::instruments: only what differs) and saved with it; the shared
    // instrument and the other scenes stay as they are.
    Scene* own = nullptr;
    if(!sceneInstrumentEditScene.empty()){
        auto si = engine->scenes.find(sceneInstrumentEditScene);
        if(si != engine->scenes.end()) own = &si->second; else sceneInstrumentEditScene.clear();
    }
    Preset work;
    if(own) work = engine->effectivePreset(*own, ref);
    Preset& p = own ? work : engine->presets[ref];
    bool ownEdited = false;
    auto touch = [&]{ if(own) ownEdited = true; else dirtyPresets.insert(ref); };
    auto storeOwn = [&]{   // the working copy back into the scene, as its difference from the shared instrument
        json d = presetOwnDiff(engine->presets[ref], work);
        if(d.empty()) own->instruments.erase(ref); else own->instruments[ref] = d;
        dirty.insert(own->name);
    };
    const GenDef* g = engine->findGen(p.gen);
    ImGui::TextColored(genColour(p.gen), "%s", p.name.c_str());
    ImGui::SameLine();
    if(ImGui::SmallButton("Close##sceneInstrumentEditor")){
        sceneInstrumentEditRef.clear();
        ImGui::EndChild();
        return;
    }
    ImGui::SameLine();
    if(ImGui::SmallButton("Show in Library##sceneInstrumentEditor")){ selPreset = ref; composeMode = 1; showTab = "Compose"; }
    if(ImGui::IsItemHovered()) ImGui::SetTooltip("The full instrument page: preview, audition, stack layers, notes");
    ImGui::SameLine();
    if(own){
        const bool has = own->instruments.is_object() && own->instruments.contains(ref);
        ImGui::BeginDisabled(!has);
        if(ImGui::SmallButton("Save to instrument##sceneInstrumentEditor")){
            engine->savePreset(work);            // the scene's version becomes the shared instrument (its file)
            dirtyPresets.erase(ref);
            own->instruments.erase(ref);
            dirty.insert(own->name);
        }
        if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Make this scene's version the shared instrument and save it to the instrument's file:\nevery scene that uses the instrument then plays it like this.");
        ImGui::SameLine();
        if(ImGui::SmallButton("Revert to instrument##sceneInstrumentEditor")){
            own->instruments.erase(ref);         // this scene plays the shared instrument again
            dirty.insert(own->name);
            work = engine->presets[ref];
        }
        if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip("Drop this scene's changes: the scene plays the shared instrument again.");
        ImGui::EndDisabled();
    }else{
        bool isDirty = dirtyPresets.count(ref) > 0;
        if(ImGui::SmallButton(isDirty ? "Save *##sceneInstrumentEditor" : "Save##sceneInstrumentEditor")){
            engine->savePreset(p);
            dirtyPresets.erase(ref);
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(!isDirty);
        if(ImGui::SmallButton("Revert##sceneInstrumentEditor")){
            try { engine->presets[ref] = Engine::readPresetFile(engine->presetPath(p)); dirtyPresets.erase(ref); }
            catch(std::exception& e){ engine->note("revert " + ref + ": " + e.what()); }
        }
        ImGui::EndDisabled();
    }
    if(immediateSwitch){
        ImGui::SameLine();
        ImGui::Checkbox("Live edits##sceneInstrument",immediateSwitch);
        if(ImGui::IsItemHovered()) ImGui::SetTooltip("Redraw playing and queued pages after instrument edits, including nested stack instruments. No Save needed to hear the edit.");
    }
    if(own){
        const bool has = own->instruments.is_object() && own->instruments.contains(ref);
        if(has) ImGui::TextColored(ImVec4(1.0f, 0.78f, 0.35f, 1), "Edited in scene %s: %d setting%s differ from the shared instrument.", own->name.c_str(),
                                   presetOwnCount(own->instruments[ref]), presetOwnCount(own->instruments[ref]) == 1 ? "" : "s");
        else ImGui::TextDisabled("Scene %s plays the shared instrument.", own->name.c_str());
        ImGui::TextDisabled("Edits here stay in this scene and are saved with the scene; the other scenes do not change.");
    }
    ImGui::Separator();
    if(p.isStack()){
        if(drawStackBlocking(p.params)) touch();
        if(ImGui::CollapsingHeader("Cover (whole instrument)"))
            if(drawCoverParams(p.params)) touch();
        if(sceneStackFor != ref){ sceneStackFor = ref; sceneStackLayer = 0; }
        for(int i = 0; i < (int)p.layers.size(); i++){
            if(i) ImGui::SameLine();
            std::string label = std::to_string(i + 1) + "##sceneStackLayer";
            if(ImGui::RadioButton(label.c_str(), sceneStackLayer == i)) sceneStackLayer = i;
        }
        if(p.layers.empty()) ImGui::TextDisabled("This Stack has no layers.");
        else {
            sceneStackLayer = ofClamp(sceneStackLayer, 0, (int)p.layers.size() - 1);
            json& layer = p.layers[sceneStackLayer];
            if(layer.contains("preset")){
                std::string nested = layer.value("preset", std::string());
                ImGui::TextWrapped("This layer plays %s.", nested.c_str());
                if(engine->presets.count(nested) && ImGui::Button("Edit nested instrument")) sceneInstrumentEditRef = nested;
            }else{
                std::string genName = layer.value("gen", std::string());
                const GenDef* layerGen = engine->findGen(genName);
                if(layerGen){
                    json params = layer.contains("params") && layer["params"].is_object() ? layer["params"] : json::object();
                    ImGui::TextDisabled("Layer %d · %s", sceneStackLayer + 1, layerGen->label.c_str());
                    if(drawParamTabs(*layerGen, params)){ layer["params"] = params; touch(); }
                }else ImGui::TextDisabled("Unknown layer generator: %s", genName.c_str());
            }
        }
    }else if(g){
        ImGui::TextDisabled("Editing %s", ref.c_str());
        if(drawParamTabs(*g, p.params)) touch();
        if(!own && ImGui::CollapsingHeader("Notes")){   // the notes describe the shared instrument
            char noteBuf[512];
            snprintf(noteBuf, sizeof(noteBuf), "%s", p.notes.c_str());
            if(ImGui::InputTextMultiline("##scenePresetNotes", noteBuf, sizeof(noteBuf), ImVec2(-1, 70 * zz))){ p.notes = noteBuf; dirtyPresets.insert(ref); }
        }
    }else{
        ImGui::TextDisabled("Unknown generator: %s", p.gen.c_str());
    }
    if(own && ownEdited) storeOwn();
    ImGui::EndChild();
}

// A scene layer's own sound (LayerDef::sound): on top of the sound engine's per-layer settings
// (Output > Sound engine, every scene). Three columns: space | EQ | partials.
inline bool Editor::drawLayerSoundScene(LayerDef& L, int layer, float sceneReverb){
    LayerSoundValues v = LayerSoundValues::from(L.sound);
    const LayerSoundValues before = v;
    const float zz = z(), iw = -(68 * zz);
    const ImVec4 hd(0.8f, 0.6f, 1.0f, 1);
    auto tip = [](const char* t){ if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s", t); };
    // a slider that goes back to its default on a double-click
    auto slider = [&](const char* label, float& x, float lo, float hi, const char* fmt, float def){
        ImGui::SliderFloat(label, &x, lo, hi, fmt);
        if(ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) x = def;
    };
    if(ImGui::BeginTable("##soundCols", 3, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_BordersInnerV)){
        ImGui::TableNextColumn();
        ImGui::PushItemWidth(iw);
        ImGui::TextColored(hd, "SPACE"); ImGui::Separator();
        {   // the layer's own reverb amount; until it is set, the scene's (shown, marked)
            float r = v.reverbSend >= 0 ? v.reverbSend : sceneReverb;
            if(ImGui::SliderFloat("Reverb##ls", &r, 0, 1, v.reverbSend >= 0 ? "%.3f" : "%.3f (scene's)")) v.reverbSend = ofClamp(r, 0, 1);
            if(ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) v.reverbSend = -1;
            tip("This layer's own send to the general reverb: 0 = dry, 1 = all of it into the reverb. Once set, it is used as it is:\nthe scene's Reverb (Sound tab) and the engine's Reverb Mult and per-layer Reverb do not scale it, so they can be at zero.\nThe reverb itself is the general one: its length is Reverb Time in Output > Sound engine (at 0.1 s there is nothing to hear).\nNot set yet: the layer follows the scene's Reverb. Double-click: back to that.");
        }
        {   // the layer's own pan and spread; until set, the engine's per-layer values (shown, marked)
            const SoundSettings* es = engineSound;
            const float ePan = es && layer < (int)es->layers.size() ? es->layers[layer].pan : 0.0f, eSpread = es && layer < (int)es->layers.size() ? es->layers[layer].spread : 1.0f;
            float p = v.pan >= -1 ? v.pan : ePan;
            if(ImGui::SliderFloat("Pan##ls", &p, -1, 1, v.pan >= -1 ? "%+.2f" : "%+.2f (engine's)")) v.pan = ofClamp(p, -1, 1);
            if(ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) v.pan = -2;
            tip("This layer's own place between left (-1) and right (+1). Once set here, the engine's per-layer Pan\n(Output > Sound engine) no longer touches this layer. Double-click: back to the engine's.");
            float sp = v.spread >= 0 ? v.spread : eSpread;
            if(ImGui::SliderFloat("Spread##ls", &sp, 0, 1, v.spread >= 0 ? "%.2f" : "%.2f (engine's)")) v.spread = ofClamp(sp, 0, 1);
            if(ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) v.spread = -1;
            tip("How wide this layer's partials are spread in stereo: 0 = mono, 1 = the full field. Its own value,\nindependent of the engine's per-layer Spread. Double-click: back to the engine's.");
        }
        ImGui::PopItemWidth();

        ImGui::TableNextColumn();
        ImGui::PushItemWidth(iw);
        ImGui::TextColored(hd, "EQ"); ImGui::SameLine(); ImGui::TextDisabled("before the reverb"); ImGui::Separator();
        slider("Low##ls", v.eqLow, -36, 18, "%+.1f dB", 0);
        tip("Low shelf: the partials below about 100 Hz, fading out by 220 Hz. Double-click: 0.");
        slider("Mid##ls", v.eqMid, -36, 18, "%+.1f dB", 0);
        tip("A bell around Mid pitch, about an octave wide. Double-click: 0.");
        slider("Mid pitch##ls", v.eqMidPitch, 24, 120, "MIDI %.0f", 72);
        tip("The bell's centre as a MIDI note: 48 = 130 Hz, 60 = 260 Hz, 72 = 520 Hz, 84 = 1 kHz, 96 = 2 kHz");
        slider("High##ls", v.eqHigh, -36, 18, "%+.1f dB", 0);
        tip("High shelf: the partials above about 2.3 kHz, fading in from 1 kHz. Double-click: 0.");
        slider("Low cut##ls", v.lowCut, 0, 127, v.lowCut > 0 ? "MIDI %.0f" : "off", 0);
        tip("Silences this layer's partials below this note (fading over half an octave). 0: off.\n36 = 65 Hz, 48 = 130 Hz, 60 = 260 Hz.");
        slider("High cut##ls", v.highCut, 12, 140, v.highCut < 140 ? "MIDI %.0f" : "off", 140);
        tip("Silences this layer's partials above this note (fading over half an octave). 140: off.\n84 = 1 kHz, 96 = 2 kHz, 108 = 4 kHz.");
        {   // the curve, MIDI 24..132
            SoundLayer sl; sl = v.applyTo(sl);
            float pts[55];
            for(int i = 0; i < 55; i++) pts[i] = 20 * std::log10(std::max(1e-3f, layerEqGain(24 + i * 2.0f, sl)));
            ImGui::PlotLines("##eqCurve", pts, 55, 0, nullptr, -36, 18, ImVec2(ImGui::CalcItemWidth(), 40 * zz));
            tip("This layer's EQ from 33 Hz (left) to 16 kHz (right), -36 to +18 dB");
        }
        ImGui::PopItemWidth();

        ImGui::TableNextColumn();
        ImGui::PushItemWidth(iw);
        ImGui::TextColored(hd, "PARTIALS"); ImGui::Separator();
        // the layer's own values, independent of the engine's (Output > Sound engine). One that was
        // never set shows and uses the engine's value, marked; double-click: back to the engine's.
        const SoundSettings eng = engineSound ? *engineSound : SoundSettings();
        auto own = [&](const char* label, float& x, float lo, float hi, float engineValue, float unit, const char* fmtOwn, const char* fmtEngine){
            float shown = (x >= 0 ? x : engineValue) * unit;
            if(ImGui::SliderFloat(label, &shown, lo, hi, x >= 0 ? fmtOwn : fmtEngine)) x = ofClamp(shown, lo, hi) / unit;
            if(ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) x = -1;
        };
        own("Detune##ls", v.detune, 0, 1, eng.detune, 1, "%.3f st", "%.3f st (engine's)");
        tip("This layer's detune between its left and right partials, in semitones: 0 = none (a plain, still sound),\nmore = a wider beating. Its own value: the engine's Detune no longer touches this layer.\nDouble-click: back to the engine's.");
        own("Amp lag##ls", v.lag, 0, 0.5f, eng.lag, 1, "%.3f s", "%.3f s (engine's)");
        tip("How slowly this layer's partials follow the image, in seconds: 0 = at once, more = softer and blurred in time.\nDouble-click: back to the engine's.");
        own("Loudness##ls", v.loudness, 0, 1, eng.loudnessBlend, 1, "%.2f", "%.2f (engine's)");
        tip("The equal-loudness curve on this layer (it lifts the lows and the very highs): 0 = flat (every partial\nas bright as the image), 1 = the full curve. Double-click: back to the engine's.");
        own("Stereo low##ls", v.spreadLow, 0, 127, eng.spreadLow, 1, "MIDI %.0f", "MIDI %.0f (engine's)");
        tip("Below this note this layer's partials stay in the centre. Double-click: back to the engine's.");
        own("Stereo high##ls", v.spreadHigh, 0, 127, eng.spreadHigh, 1, "MIDI %.0f", "MIDI %.0f (engine's)");
        tip("From this note up this layer's partials are fully spread (how wide: Spread, left). Double-click: back to the engine's.");
        own("Ducking##ls", v.duckDepth, 0, 1, eng.duckDepth, 1, "%.2f", "%.2f (engine's)");
        tip("How deep the kick ducks this layer's low partials: 0 = never ducked, 1 = down to silence.\nOnly with \"Duck Full Image\" off in Output > Sound engine (on, the kick ducks the whole mix after the layers).\nDouble-click: back to the engine's.");
        own("Attack##ls", v.attack, 0.2f, 30, eng.attack, 1000, "%.1f ms", "%.1f ms (engine's)");
        tip("This layer's attack out of silence, in milliseconds. Only with Sharp attacks on. Double-click: back to the engine's.");
        ImGui::TextDisabled("Volume: the layer's own row.");
        ImGui::PopItemWidth();
        ImGui::EndTable();
    }
    if(before.any() && ImGui::SmallButton("Back to the defaults##ls")) v = LayerSoundValues();
    if(v == before) return false;
    L.sound = v.toJson();
    if(L.sound.empty()) L.sound = json();
    return true;
}

// A scene layer's own effects (LayerDef::fx): the same controls as the Post-processing tab, on the
// scene's values. The scene on stage shows them at once (the node's controls follow it).
inline bool Editor::drawLayerFxScene(LayerDef& L, int layer){
    LayerFxValues v = LayerFxValues::from(L.fx, layer);
    const LayerFxValues before = v;
    if(layerFxOn){
        bool on = layerFxOn->get();
        if(ImGui::Checkbox("Layer effects on", &on)) *layerFxOn = on;
        if(ImGui::IsItemHovered()) ImGui::SetTooltip("The master switch for every layer of every scene (saved with the patch; also in Post-processing)");
    }
    // three columns, in the order the effects act: blur, mask, echo, and the trail last (under the blur)
    const float zz = z(), iw = -(68 * zz);
    const ImVec4 hd(0.8f, 0.6f, 1.0f, 1);
    auto tip = [](const char* t){ if(ImGui::IsItemHovered()) ImGui::SetTooltip("%s", t); };
    if(ImGui::BeginTable("##fxCols", 3, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_BordersInnerV)){
        ImGui::TableNextColumn();
        ImGui::PushItemWidth(iw);
        ImGui::TextColored(hd, "1  BLUR"); ImGui::Separator();
        ImGui::SliderFloat("H##blur", &v.hBlur, 0, 60, "%.1f px");
        tip("Blurs this layer horizontally (Gaussian sigma, px); the edges repeat, nothing comes from outside");
        ImGui::SliderFloat("V##blur", &v.vBlur, 0, 60, "%.1f px");
        tip("Blurs this layer vertically (Gaussian sigma, px): the sound's partials smear into their neighbours.");
        ImGui::Spacing();
        ImGui::TextColored(hd, "4  TRAIL"); ImGui::SameLine(); ImGui::TextDisabled("last"); ImGui::Separator();
        ImGui::SliderFloat("Length##trail", &v.trail, 0, 16, "%.2f beats");
        tip("A tail behind what moves (to the right of it), fading like a reverb: its length in beats\n(whatever the layer's speed). At the header it sounds like a reverb.\nIt comes last: the echo's repeats have tails too.");
        ImGui::SliderFloat("Level##trail", &v.trailLevel, 0, 1, "%.2f");
        tip("How bright the tail starts (1: as bright as what leaves it)");
        ImGui::SliderFloat("Low-pass##trail", &v.trailLow, 0, 1, "%.2f");
        tip("Fades the tail's high pitches (the top of the picture) with a soft slope: there the tail is shorter and fainter,\nso the highs die away sooner, as in a reverb. 1: open.");
        ImGui::SliderFloat("High-pass##trail", &v.trailHigh, 0, 1, "%.2f");
        tip("Fades the tail's low pitches (the bottom of the picture) with a soft slope: there the tail is shorter and fainter. 0: open.");
        ImGui::Spacing();
        ImGui::TextColored(hd, "5  ANTITRAIL"); ImGui::Separator();
        ImGui::SliderFloat("Length##anti", &v.anti, 0, 16, "%.2f beats");
        tip("The trail's mirror: a tail to the LEFT of each thing, ahead of it, its length in beats.\nThe header meets it first: a sound swells in before it arrives (like a reverse reverb). 0: off.");
        ImGui::SliderFloat("Level##anti", &v.antiLevel, 0, 1, "%.2f");
        tip("How bright the tail is where it meets the thing (1: as bright as the thing)");
        ImGui::SliderFloat("Low-pass##anti", &v.antiLow, 0, 1, "%.2f");
        tip("Fades the tail's high pitches (the top of the picture) with a soft slope: there the tail is shorter and fainter,\nso the highs die away sooner, as in a reverb. 1: open.");
        ImGui::SliderFloat("High-pass##anti", &v.antiHigh, 0, 1, "%.2f");
        tip("Fades the tail's low pitches (the bottom of the picture) with a soft slope: there the tail is shorter and fainter. 0: open.");
        ImGui::PopItemWidth();

        ImGui::TableNextColumn();
        ImGui::PushItemWidth(iw);
        ImGui::TextColored(hd, "2  PERLIN MASK"); ImGui::Separator();
        ImGui::SliderFloat("Amount##mask", &v.maskAmount, 0, 1, "%.2f");
        tip("Masks this layer after its blur and before its echo and trail: what the mask hides has no repeats and no tail,\nand what it leaves keeps them whole. Heard and seen. 0: off.");
        ImGui::SliderFloat("Width##mask", &v.maskWidth, 0.125f, 32, "%.3f beats");
        tip("Noise cell width, in beats");
        ImGui::SliderFloat("Height##mask", &v.maskHeight, 0.01f, 2, "%.3f");
        tip("Noise cell height as a fraction of the layer height; independent of resolution.");
        ImGui::SliderFloat("Contrast##mask", &v.maskContrast, 0.1f, 8, "%.2f");
        ImGui::SliderFloat("Threshold##mask", &v.maskThreshold, 0, 1, "%.2f");
        tip("0: soft Perlin mask. Above 0: cut the noise into open / closed regions.");
        ImGui::SliderFloat("Blur##mask", &v.maskBlur, 0, 60, "%.1f px");
        tip("Gaussian blur after the threshold, applied only to the mask. 0: off.");
        ImGui::SliderInt("Seed##mask", &v.maskSeed, 0, 65535);
        ImGui::Checkbox("Invert##mask", &v.maskInvert);
        ImGui::SameLine();
        ImGui::Checkbox("Animated##mask", &v.maskAnimate);
        if(v.maskAnimate){
            ImGui::SliderFloat("Speed##mask", &v.maskSpeed, 0, 4, "%.3f / beat");
            tip("Perlin evolution per musical beat. Follows the playback speed; goes on while paused when\n\"Effects go on while paused\" is ticked (Scroll tab).");
        }
        ImGui::PopItemWidth();

        ImGui::TableNextColumn();
        ImGui::PushItemWidth(iw);
        ImGui::TextColored(hd, "3  ECHO"); ImGui::Separator();
        echoNoteCombo("Time##echo", v.echo);
        ImGui::SliderFloat("Beats##echo", &v.echo, 0, 8, "%.3f");
        tip("The same time, free (in beats): for times between the note values. 0: off.");
        ImGui::SliderFloat("Feedback##echo", &v.echoFeedback, 0, 0.95f, "%.2f");
        tip("Each repeat's level over the one before. 0: one repeat.");
        ImGui::SliderFloat("Mix##echo", &v.echoMix, 0, 1, "%.2f");
        tip("The first repeat's level (1: as bright as the original). 0: no echo.");
        ImGui::SliderFloat("Low-pass##echo", &v.echoLow, 0, 1, "%.2f");
        tip("Fades the repeats' high pitches (the top of the picture) with a soft slope; each repeat is\nfiltered once more, so they get darker as they go. 1: open.");
        ImGui::SliderFloat("High-pass##echo", &v.echoHigh, 0, 1, "%.2f");
        tip("Fades the repeats' low pitches (the bottom of the picture) with a soft slope; each repeat is\nfiltered once more, so they get thinner as they go. 0: open.");
        ImGui::PopItemWidth();
        ImGui::EndTable();
    }
    if(before.any() && ImGui::SmallButton("No effects on this layer")) v = LayerFxValues::from(json(), layer);
    if(v == before) return false;
    L.fx = v.toJson(layer);
    if(L.fx.empty()) L.fx = json();
    return true;
}

} // namespace forms
