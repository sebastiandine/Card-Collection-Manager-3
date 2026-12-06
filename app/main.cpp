// Composition root: builds the dependency graph from the bottom up and hands
// it to the Qt Widgets UI layer. This is the only place where concrete adapter
// types are mentioned - everything downstream depends on interfaces.

#include "ccm/domain/DigiBattle99Card.hpp"
#include "ccm/domain/MagicCard.hpp"
#include "ccm/domain/PokemonCard.hpp"
#include "ccm/domain/YuGiOhBandaiCard.hpp"
#include "ccm/domain/YuGiOhCard.hpp"
#include "ccm/games/digibattle99/DigiBattle99GameModule.hpp"
#include "ccm/games/magic/MagicGameModule.hpp"
#include "ccm/games/pokemon/PokemonGameModule.hpp"
#include "ccm/games/pokemonjp/JapanesePokemonEnCatalog.hpp"
#include "ccm/games/pokemonjp/JapanesePokemonGameModule.hpp"
#include "ccm/games/yugioh/YuGiOhGameModule.hpp"
#include "ccm/games/yugiohbandai/YuGiOhBandaiGameModule.hpp"
#include "ccm/infra/CprHttpClient.hpp"
#include "ccm/infra/JsonCollectionRepository.hpp"
#include "ccm/infra/JsonSetRepository.hpp"
#include "ccm/infra/LocalImageStore.hpp"
#include "ccm/infra/LocalPreviewByteCache.hpp"
#include "ccm/infra/StdFileSystem.hpp"
#include "ccm/services/CardPreviewService.hpp"
#include "ccm/services/CollectionService.hpp"
#include "ccm/services/ConfigService.hpp"
#include "ccm/services/DigiBattle99SetCatalogService.hpp"
#include "ccm/services/PokemonSetCatalogService.hpp"
#include "ccm/services/YuGiOhBandaiSetCatalogService.hpp"
#include "ccm/services/YuGiOhSetCatalogService.hpp"
#include "ccm/services/ImageService.hpp"
#include "ccm/services/SetService.hpp"
#include "ccm/ui/AppContext.hpp"
#include "ccm/ui/DigiBattle99GameView.hpp"
#include "ccm/ui/MagicGameView.hpp"
#include "ccm/ui/MainWindow.hpp"
#include "ccm/ui/PokemonGameView.hpp"
#include "ccm/ui/YuGiOhBandaiGameView.hpp"
#include "ccm/ui/YuGiOhGameView.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QIcon>
#include <QMessageBox>
#include <QString>

#include <filesystem>
#include <memory>
#include <string>

namespace {

// All Game::X -> directory string mappings live in one place. Eliminates the
// need for the repositories to know about concrete game module classes.
std::string dirNameForGame(ccm::Game g) {
    switch (g) {
        case ccm::Game::Magic:           return "magic";
        case ccm::Game::Pokemon:         return "pokemon";
        case ccm::Game::YuGiOh:          return "yugioh";
        case ccm::Game::DigiBattle99:    return "digibattle99";
        case ccm::Game::YuGiOhBandai:    return "yugiohbandai";
        case ccm::Game::JapanesePokemon: return "pokemon";
    }
    return "magic";
}

}  // namespace

namespace {

struct AppGraph {
    std::unique_ptr<ccm::StdFileSystem>                              fs;
    std::unique_ptr<ccm::ConfigService>                              config;
    std::unique_ptr<ccm::CprHttpClient>                              http;
    std::unique_ptr<ccm::MagicGameModule>                            magicMod;
    std::unique_ptr<ccm::PokemonGameModule>                          pokeMod;
    std::unique_ptr<ccm::YuGiOhGameModule>                           ygoMod;
    std::unique_ptr<ccm::DigiBattle99GameModule>                     digiBattle99Mod;
    std::unique_ptr<ccm::YuGiOhBandaiGameModule>                     ygoBandaiMod;
    std::unique_ptr<ccm::JapanesePokemonGameModule>                  jpPokeMod;
    std::unique_ptr<ccm::JsonCollectionRepository<ccm::MagicCard>>   magicRepo;
    std::unique_ptr<ccm::JsonCollectionRepository<ccm::PokemonCard>> pokeRepo;
    std::unique_ptr<ccm::JsonCollectionRepository<ccm::YuGiOhCard>>  ygoRepo;
    std::unique_ptr<ccm::JsonCollectionRepository<ccm::DigiBattle99Card>> digiBattle99Repo;
    std::unique_ptr<ccm::JsonCollectionRepository<ccm::YuGiOhBandaiCard>> ygoBandaiRepo;
    std::unique_ptr<ccm::JsonSetRepository>                          setRepo;
    std::unique_ptr<ccm::DigiBattle99SetCatalogService>              digiBattle99CatalogStore;
    std::unique_ptr<ccm::YuGiOhSetCatalogService>                    ygoCatalogStore;
    std::unique_ptr<ccm::YuGiOhBandaiSetCatalogService>              ygoBandaiCatalogStore;
    std::unique_ptr<ccm::PokemonSetCatalogService>                   pokeCatalogStore;
    std::unique_ptr<ccm::LocalImageStore>                            imgStore;
    std::unique_ptr<ccm::ImageService>                               imgSvc;
    std::unique_ptr<ccm::CollectionService<ccm::MagicCard>>          magicCollSvc;
    std::unique_ptr<ccm::CollectionService<ccm::PokemonCard>>        pokeCollSvc;
    std::unique_ptr<ccm::CollectionService<ccm::YuGiOhCard>>         ygoCollSvc;
    std::unique_ptr<ccm::CollectionService<ccm::DigiBattle99Card>>   digiBattle99CollSvc;
    std::unique_ptr<ccm::CollectionService<ccm::YuGiOhBandaiCard>>   ygoBandaiCollSvc;
    std::unique_ptr<ccm::SetService>                                 setSvc;
    std::unique_ptr<ccm::LocalPreviewByteCache>                      previewCache;
    std::unique_ptr<ccm::CardPreviewService>                         previewSvc;
    std::unique_ptr<ccm::ui::MagicGameView>                          magicView;
    std::unique_ptr<ccm::ui::PokemonGameView>                        pokeView;
    std::unique_ptr<ccm::ui::YuGiOhGameView>                         ygoView;
    std::unique_ptr<ccm::ui::DigiBattle99GameView>                   digiBattle99View;
    std::unique_ptr<ccm::ui::YuGiOhBandaiGameView>                   ygoBandaiView;
    std::unique_ptr<ccm::ui::AppContext>                             ctx;
};

}  // namespace

int main(int argc, char** argv) {
    QApplication application(argc, argv);
    QApplication::setStyle(QStringLiteral("Fusion"));
    application.setApplicationName(QStringLiteral("Card Collection Manager 3"));
    application.setWindowIcon(QIcon(QStringLiteral(":/app-icon.ico")));

    const std::filesystem::path exeDir =
        std::filesystem::path(QCoreApplication::applicationFilePath().toStdWString()).parent_path();
    const auto configPath = exeDir / "config.json";
    const auto defaultDataDir =
        std::filesystem::path(QDir::homePath().toStdWString()) / "ccm3-data";

    AppGraph graph;

        // --- build the dependency graph -----------------------------------
    graph.fs = std::make_unique<ccm::StdFileSystem>();
    graph.config = std::make_unique<ccm::ConfigService>(*graph.fs, configPath, defaultDataDir);

    if (auto init = graph.config->initialize(); !init) {
        QMessageBox::critical(nullptr, QStringLiteral("Startup error"),
                              QString::fromUtf8(("Failed to load configuration: " + init.error()).c_str()));
        return 1;
    }

    graph.http = std::make_unique<ccm::CprHttpClient>();
    graph.magicMod = std::make_unique<ccm::MagicGameModule>(*graph.http);
    graph.pokeMod = std::make_unique<ccm::PokemonGameModule>(*graph.http);
    graph.ygoMod = std::make_unique<ccm::YuGiOhGameModule>(*graph.http);
    graph.digiBattle99Mod = std::make_unique<ccm::DigiBattle99GameModule>(*graph.http);
    graph.ygoBandaiMod = std::make_unique<ccm::YuGiOhBandaiGameModule>(*graph.http);

    ccm::JapanesePokemonEnCatalog jpCatalog;
    {
        const auto catalogPath = exeDir / "assets" / "pokemon_jp_en_catalog.json";
        if (auto text = graph.fs->readText(catalogPath); text) {
            if (auto parsed = ccm::JapanesePokemonEnCatalog::parse(text.value()); parsed) {
                jpCatalog = std::move(parsed).value();
            }
        }
    }
    graph.jpPokeMod =
        std::make_unique<ccm::JapanesePokemonGameModule>(*graph.http, std::move(jpCatalog));

    graph.magicRepo = std::make_unique<ccm::JsonCollectionRepository<ccm::MagicCard>>(
        *graph.fs, *graph.config, &dirNameForGame);
    graph.pokeRepo = std::make_unique<ccm::JsonCollectionRepository<ccm::PokemonCard>>(
        *graph.fs, *graph.config, &dirNameForGame);
    graph.ygoRepo = std::make_unique<ccm::JsonCollectionRepository<ccm::YuGiOhCard>>(
        *graph.fs, *graph.config, &dirNameForGame);
    graph.digiBattle99Repo = std::make_unique<ccm::JsonCollectionRepository<ccm::DigiBattle99Card>>(
        *graph.fs, *graph.config, &dirNameForGame);
    graph.ygoBandaiRepo = std::make_unique<ccm::JsonCollectionRepository<ccm::YuGiOhBandaiCard>>(
        *graph.fs, *graph.config, &dirNameForGame);
    graph.setRepo = std::make_unique<ccm::JsonSetRepository>(*graph.fs, *graph.config, &dirNameForGame);
    graph.digiBattle99CatalogStore = std::make_unique<ccm::DigiBattle99SetCatalogService>(
        *graph.fs, *graph.config, &dirNameForGame);
    graph.ygoCatalogStore =
        std::make_unique<ccm::YuGiOhSetCatalogService>(*graph.fs, *graph.config, &dirNameForGame);
    graph.ygoMod->setCatalogService(graph.ygoCatalogStore.get());
    graph.ygoBandaiCatalogStore = std::make_unique<ccm::YuGiOhBandaiSetCatalogService>(
        *graph.fs, *graph.config, &dirNameForGame);
    graph.pokeCatalogStore =
        std::make_unique<ccm::PokemonSetCatalogService>(*graph.fs, *graph.config, &dirNameForGame);
    graph.imgStore = std::make_unique<ccm::LocalImageStore>(*graph.fs, *graph.config, &dirNameForGame);

    graph.imgSvc = std::make_unique<ccm::ImageService>(*graph.imgStore);
    graph.magicCollSvc = std::make_unique<ccm::CollectionService<ccm::MagicCard>>(
        *graph.magicRepo, *graph.imgStore);
    graph.pokeCollSvc = std::make_unique<ccm::CollectionService<ccm::PokemonCard>>(
        *graph.pokeRepo, *graph.imgStore);
    graph.ygoCollSvc = std::make_unique<ccm::CollectionService<ccm::YuGiOhCard>>(
        *graph.ygoRepo, *graph.imgStore);
    graph.digiBattle99CollSvc = std::make_unique<ccm::CollectionService<ccm::DigiBattle99Card>>(
        *graph.digiBattle99Repo, *graph.imgStore);
    graph.ygoBandaiCollSvc = std::make_unique<ccm::CollectionService<ccm::YuGiOhBandaiCard>>(
        *graph.ygoBandaiRepo, *graph.imgStore);
    graph.setSvc = std::make_unique<ccm::SetService>(*graph.setRepo);
    graph.setSvc->registerModule(graph.magicMod.get());
    graph.setSvc->registerModule(graph.pokeMod.get());
    graph.setSvc->registerModule(graph.ygoMod.get());
    graph.setSvc->registerModule(graph.digiBattle99Mod.get());
    graph.setSvc->registerModule(graph.ygoBandaiMod.get());
    graph.setSvc->registerModule(graph.jpPokeMod.get());

    // Preview cache sits next to the executable (same scope as config.json),
    // not inside the user-configurable data directory.
    graph.previewCache = std::make_unique<ccm::LocalPreviewByteCache>(
        *graph.fs, exeDir / ".cache" / "preview-cache");
    graph.previewSvc = std::make_unique<ccm::CardPreviewService>(
        *graph.http, graph.previewCache.get(), graph.fs.get(), exeDir / "assets");
    graph.previewSvc->registerModule(*graph.magicMod);
    graph.previewSvc->registerModule(*graph.pokeMod);
    graph.previewSvc->registerModule(*graph.ygoMod);
    graph.previewSvc->registerModule(*graph.digiBattle99Mod);
    graph.previewSvc->registerModule(*graph.ygoBandaiMod);
    graph.previewSvc->registerModule(*graph.jpPokeMod);

    graph.magicView = std::make_unique<ccm::ui::MagicGameView>(
        *graph.config, *graph.magicCollSvc, *graph.setSvc, *graph.imgSvc, *graph.previewSvc,
        *graph.magicMod);
    graph.pokeView = std::make_unique<ccm::ui::PokemonGameView>(
        *graph.config, *graph.pokeCollSvc, *graph.setSvc, *graph.imgSvc, *graph.previewSvc,
        *graph.pokeMod, *graph.jpPokeMod, *graph.pokeCatalogStore);
    graph.ygoView = std::make_unique<ccm::ui::YuGiOhGameView>(
        *graph.config, *graph.ygoCollSvc, *graph.setSvc, *graph.imgSvc, *graph.previewSvc,
        *graph.ygoMod, *graph.ygoCatalogStore);
    graph.digiBattle99View = std::make_unique<ccm::ui::DigiBattle99GameView>(
        *graph.config, *graph.digiBattle99CollSvc, *graph.setSvc, *graph.imgSvc, *graph.previewSvc,
        *graph.digiBattle99Mod, *graph.digiBattle99CatalogStore);
    graph.ygoBandaiView = std::make_unique<ccm::ui::YuGiOhBandaiGameView>(
        *graph.config, *graph.ygoBandaiCollSvc, *graph.setSvc, *graph.imgSvc, *graph.previewSvc,
        *graph.ygoBandaiMod, *graph.ygoBandaiCatalogStore);

    graph.ctx = std::make_unique<ccm::ui::AppContext>(ccm::ui::AppContext{
        *graph.config,
        *graph.setSvc,
        *graph.imgSvc,
        *graph.previewSvc,
        *graph.magicMod,
        *graph.pokeMod,
        *graph.ygoMod,
        *graph.digiBattle99Mod,
        *graph.ygoBandaiMod,
        *graph.jpPokeMod,
        {graph.magicView.get(), graph.pokeView.get(), graph.ygoView.get(),
         graph.ygoBandaiView.get(), graph.digiBattle99View.get()},
    });

    ccm::ui::MainWindow window(*graph.ctx);
    window.show();
    return application.exec();
}
