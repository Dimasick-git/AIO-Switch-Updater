#pragma once

#include <borealis.hpp>
#include <json.hpp>

#include "constants.hpp"
#include "ryazhenka_catalog.hpp"

class ListDownloadTab : public brls::List
{
private:
    nlohmann::ordered_json nxlinks;
    std::string currentCheatsVer = "";
    std::string newCheatsVer = "";
    contentType type;
    void createList();
    void createList(contentType type);
    void createCheatSlipItem();
    void createGbatempItem();
    void createGfxItem();
    void createNxCheatCodeItem();
    void setDescription();
    void setDescription(contentType type);
    void displayNotFound();
    void startFirmwareRequest();
    void populateFirmwareList(const ryazhenka::catalog::Links& releases);
    brls::ListItem* reload = nullptr;
    ryazhenka::catalog::MetadataRequest firmwareRequest;
    bool fetching = false;
    bool firmwarePopulated = false;

public:
    ListDownloadTab(const contentType type, const nlohmann::ordered_json& nxlinks = nlohmann::ordered_json::object());
    void willAppear(bool resetState = false) override;
    void willDisappear(bool resetState = false) override;
    void draw(NVGcontext* vg, int x, int y, unsigned width, unsigned height,
              brls::Style* style, brls::FrameContext* ctx) override;
    static void appendLinks(brls::List& list, contentType type, const ryazhenka::catalog::Links& links);
};