// CharGraphPages.h -- TEST-ONLY: the CodeData and children of a profession graph page of a given layout, generated from the layout tables of SwgCuiSkills2ProfessionGraph.
#ifndef SWG_TESTS_SWGCUICHARACTER_GRAPHPAGES_H
#define SWG_TESTS_SWGCUICHARACTER_GRAPHPAGES_H

#include "SwgCuiSkills2ProfessionGraph.h"

#include <string>

namespace CharTest
{
    // the children and the CodeData of one graph page of `type` ("keys" receives the CodeData attributes)
    inline std::string graphPageBody(int type, std::string &keys)
    {
        std::string body;
        auto add = [&](const std::string &tag, const std::string &name, const char *attrs = "") {
            keys += " " + name + "='" + name + "'";
            body += "<" + tag + " Name='" + name + "'" + attrs + "/>";
        };
        add("Button", "buttonNovice");
        add("Button", "buttonMaster");
        keys += " barExp='barExp'";
        body += "<Page Name='barExp' Size='10,20'><Image Name='fill' Size='10,0'/></Page>";
        add("ButtonStyle", "buttonStyleAcquired");
        add("ButtonStyle", "buttonStyleUnavailable");
        const int rows = SwgCuiSkills2ProfessionGraph::getRowCount(type);
        for (int r = 0; r < rows; ++r)
        {
            for (int c = 0; c < SwgCuiSkills2ProfessionGraph::getBoxCount(type, r); ++c)
                add("Button", "buttonDiscipline_" + std::to_string(r) + "_" + std::to_string(c), " Size='50,40'");
            for (int c = 0; c < 6; ++c)
                add("Text", "textDisciplineNext_" + std::to_string(r) + "_" + std::to_string(c));
        }
        for (int i = 0; i < SwgCuiSkills2ProfessionGraph::getNextTextCount(type); ++i)
            add("Text", "textNext_" + std::to_string(i));
        for (int i = 0; i < SwgCuiSkills2ProfessionGraph::getPrevTextCount(type); ++i)
            add("Text", "textPrev_" + std::to_string(i));
        return body;
    }


    // the whole profession page (name `pageName`): the five graph pages and the widgets of SwgCuiSkills2Profession, with its CodeData
    inline std::string professionPageXml(const std::string &pageName, const char *size = "600,400")
    {
        static const char *const graphNames[6] = { "", "pageGraph1x4", "pageGraph2x4", "pageGraph3x4", "pageGraph4x4", "pageGraphPyramid" };
        std::string data;
        std::string children;
        for (int g = 1; g <= 5; ++g)
        {
            data += std::string(" ") + graphNames[g] + "='" + graphNames[g] + "'";
            std::string k;
            const std::string b = graphPageBody(g, k);
            children += std::string("<Page Name='") + graphNames[g] + "' Size='300,200'><Data Name='CodeData'" + k + "/>" + b + "</Page>";
        }
        const char *const others[][2] = { { "textProfName", "Text" }, { "textSkillName", "Text" }, { "tableSkillMods", "Table" }, { "tableCommands", "Table" }, { "buttonSurrender", "Button" },
                                          { "pageLearningCost", "Page" }, { "pageLearningRecover", "Page" }, { "pageLearningCurrent", "Page" }, { "textSurrender", "Text" },
                                          { "textAcquire", "Text" }, { "textSkillPoints", "Text" }, { "textExpRequired", "Text" }, { "barExp", "Page" } };
        for (size_t i = 0; i < sizeof(others) / sizeof(others[0]); ++i)
        {
            data += std::string(" ") + others[i][0] + "='" + others[i][0] + "'";
            children += std::string("<") + others[i][1] + " Name='" + others[i][0] + "'" + (std::string(others[i][1]) == "Page" ? " Size='100,10'" : "") + "/>";
        }
        return "<Page Name='" + pageName + "' Size='" + size + "'><Data Name='CodeData'" + data + "/>" + children + "</Page>";
    }
}

#endif
