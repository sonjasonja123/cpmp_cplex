// =============================================================================
//  Kapacitirani p-medijan problem (CPMP) - egzaktno resavanje CPLEX-om
//  Domaci zadatak, Metaheuristicke metode (MATF)
//
//  Model (Lorena & Senne 2004; Stefanello i dr. 2014):
//    min  sum_i sum_j d_ij x_ij                                   (1)
//    s.t. sum_j x_jj = p                                          (2)
//         sum_j x_ij = 1                 za svako i               (3)
//         x_ij <= x_jj                   za svako i, j (i != j)   (4)
//         sum_i q_i x_ij <= Q_j x_jj     za svako j               (5)
//         x_ij u {0,1}                                            (6)
//
//  Upotreba:
//    cpmp.exe instanca.txt [opcije]
//      --bez4           model bez ogranicenja (4) (slabija formulacija)
//      --tl  SEKUNDE    vremensko ogranicenje (podrazumevano 7200)
//      --threads K      broj niti (podrazumevano 4; 0 = sve koje CPLEX hoce)
//      --out FAJL.csv   CSV sa rezultatima (podrazumevano rezultati.csv)
//      --dir FOLDER     folder za resenja i logove (podrazumevano resenja)
//
//  Format instance:
//    n p
//    q_1 ... q_n
//    Q_1 ... Q_n
//    d_11 ... d_1n
//    ...            (n redova matrice udaljenosti)
//    777
// =============================================================================

#include <ilcplex/ilocplex.h>

#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

ILOSTLBEGIN

// ----------------------------------------------------------------------------
//  Instanca
// ----------------------------------------------------------------------------
struct Instance {
    std::string name;
    int n = 0, p = 0;
    std::vector<double> q;               // potraznje
    std::vector<double> Q;               // kapaciteti
    std::vector<std::vector<double>> d;  // udaljenosti
};

static std::string baseName(const std::string& path) {
    size_t slash = path.find_last_of("/\\");
    std::string file = (slash == std::string::npos) ? path : path.substr(slash + 1);
    size_t dot = file.find_last_of('.');
    return (dot == std::string::npos) ? file : file.substr(0, dot);
}

static Instance readInstance(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("Ne mogu da otvorim fajl: " + path);

    Instance inst;
    inst.name = baseName(path);
    in >> inst.n >> inst.p;
    if (!in || inst.n <= 0 || inst.p <= 0 || inst.p > inst.n)
        throw std::runtime_error("Neispravno n ili p u fajlu " + path);

    const int n = inst.n;
    inst.q.resize(n);
    inst.Q.resize(n);
    inst.d.assign(n, std::vector<double>(n));
    for (int i = 0; i < n; ++i) in >> inst.q[i];
    for (int j = 0; j < n; ++j) in >> inst.Q[j];
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) in >> inst.d[i][j];

    int check = 0;
    in >> check;
    if (!in || check != 777)
        throw std::runtime_error("Kontrolni broj 777 nije procitan - fajl je neispravan: " + path);
    return inst;
}

// ----------------------------------------------------------------------------
//  Provera resenja nezavisno od CPLEX-a
//  assign[i] = medijana kojoj je cvor i dodeljen
// ----------------------------------------------------------------------------
static bool validate(const Instance& inst, const std::vector<int>& assign,
                     double reportedObj, std::string& msg) {
    const int n = inst.n;
    std::vector<char> isMedian(n, 0);
    std::vector<double> load(n, 0.0);
    double cost = 0.0;

    for (int i = 0; i < n; ++i) {
        int j = assign[i];
        if (j < 0) { msg = "cvor " + std::to_string(i + 1) + " nije dodeljen"; return false; }
        isMedian[j] = 1;
        load[j] += inst.q[i];
        cost += inst.d[i][j];
    }
    int numMedians = 0;
    for (int j = 0; j < n; ++j) {
        if (!isMedian[j]) continue;
        ++numMedians;
        if (assign[j] != j) { msg = "medijana " + std::to_string(j + 1) + " nije dodeljena sama sebi"; return false; }
        if (load[j] > inst.Q[j] + 1e-6) { msg = "prekoracen kapacitet medijane " + std::to_string(j + 1); return false; }
    }
    if (numMedians != inst.p) {
        msg = "broj medijana je " + std::to_string(numMedians) + ", a treba " + std::to_string(inst.p);
        return false;
    }
    if (std::fabs(cost - reportedObj) > 1e-4 * std::max(1.0, std::fabs(cost))) {
        std::ostringstream os;
        os << "preracunat trosak " << cost << " != CPLEX " << reportedObj;
        msg = os.str();
        return false;
    }
    msg = "OK";
    return true;
}

// ----------------------------------------------------------------------------
//  Zapis jednog reda u CSV (zaglavlje se pise samo ako fajl ne postoji)
// ----------------------------------------------------------------------------
struct Result {
    std::string instance, formulation, status, valid = "-";
    int n = 0, p = 0;
    bool hasSolution = false;
    double obj = 0, bound = 0, gapPct = 0, time = 0;
    long long iterations = 0, nodes = 0;
};

static void appendCsv(const std::string& path, const Result& r) {
    bool exists = std::ifstream(path).good();
    std::ofstream out(path, std::ios::app);
    if (!exists)
        out << "instanca,n,p,formulacija,status,rezultat,donja_granica,gap_proc,"
               "vreme_s,iteracije,cvorovi,validno\n";
    out << std::fixed << std::setprecision(2);
    out << r.instance << ',' << r.n << ',' << r.p << ',' << r.formulation << ','
        << r.status << ',';
    if (r.hasSolution) out << r.obj; else out << "-";
    out << ',' << r.bound << ',';
    if (r.hasSolution) out << std::setprecision(4) << r.gapPct << std::setprecision(2); else out << "-";
    out << ',' << r.time << ',' << r.iterations << ',' << r.nodes << ',' << r.valid << '\n';
}

// ----------------------------------------------------------------------------
int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Upotreba: cpmp.exe instanca.txt [--bez4] [--tl 7200] [--threads 4] "
                     "[--out rezultati.csv] [--dir resenja]\n";
        return 1;
    }

    std::string instPath = argv[1];
    bool withC4 = true;
    double timeLimit = 7200.0;
    int threads = 4;
    std::string csvPath = "rezultati.csv";
    std::string outDir = "resenja";

    for (int a = 2; a < argc; ++a) {
        std::string arg = argv[a];
        if (arg == "--bez4") withC4 = false;
        else if (arg == "--tl" && a + 1 < argc) timeLimit = std::stod(argv[++a]);
        else if (arg == "--threads" && a + 1 < argc) threads = std::stoi(argv[++a]);
        else if (arg == "--out" && a + 1 < argc) csvPath = argv[++a];
        else if (arg == "--dir" && a + 1 < argc) outDir = argv[++a];
        else { std::cerr << "Nepoznata opcija: " << arg << "\n"; return 1; }
    }

    Instance inst;
    try {
        inst = readInstance(instPath);
    } catch (const std::exception& e) {
        std::cerr << "GRESKA: " << e.what() << "\n";
        return 1;
    }

    Result res;
    res.instance = inst.name;
    res.n = inst.n;
    res.p = inst.p;
    res.formulation = withC4 ? "sa4" : "bez4";
    const std::string tag = inst.name + "_" + res.formulation;
    const int n = inst.n;

    // Folder outDir mora da postoji (napravi ga run_all.py ili rucno)
    std::ofstream logFile(outDir + "/" + tag + ".log");
    if (!logFile) {
        std::cerr << "GRESKA: folder '" << outDir << "' ne postoji - napravi ga pre pokretanja\n";
        return 1;
    }

    std::cout << "Instanca " << inst.name << " (n=" << n << ", p=" << inst.p
              << ", formulacija " << res.formulation << ")\n";

    IloEnv env;
    try {
        IloModel model(env);

        // x[i][j] = 1 ako je cvor i dodeljen medijani j; x[j][j] = 1 ako je j medijana
        IloArray<IloBoolVarArray> x(env, n);
        for (int i = 0; i < n; ++i) x[i] = IloBoolVarArray(env, n);

        // (1) funkcija cilja
        IloExpr obj(env);
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                if (inst.d[i][j] != 0.0) obj += inst.d[i][j] * x[i][j];
        model.add(IloMinimize(env, obj));
        obj.end();

        // (2) tacno p medijana
        IloExpr numMed(env);
        for (int j = 0; j < n; ++j) numMed += x[j][j];
        model.add(numMed == inst.p);
        numMed.end();

        // (3) svaki cvor dodeljen tacno jednoj medijani
        for (int i = 0; i < n; ++i) model.add(IloSum(x[i]) == 1);

        // (4) dodela samo otvorenoj medijani
        if (withC4)
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j)
                    if (i != j) model.add(x[i][j] - x[j][j] <= 0);

        // (5) kapacitet medijane
        for (int j = 0; j < n; ++j) {
            IloExpr load(env);
            for (int i = 0; i < n; ++i) load += inst.q[i] * x[i][j];
            model.add(load - inst.Q[j] * x[j][j] <= 0);
            load.end();
        }

        IloCplex cplex(model);
        cplex.setOut(logFile);
        cplex.setWarning(logFile);
        cplex.setParam(IloCplex::Param::TimeLimit, timeLimit);
        cplex.setParam(IloCplex::Param::Threads, threads);
        cplex.setParam(IloCplex::Param::MIP::Tolerances::MIPGap, 0.0);   // trazimo pravi optimum
        cplex.setParam(IloCplex::Param::MIP::Strategy::File, 3);         // stablo na disk kad ponestane RAM-a
        cplex.setParam(IloCplex::Param::WorkDir, outDir.c_str());

        double start = cplex.getCplexTime();
        bool found = cplex.solve();
        res.time = cplex.getCplexTime() - start;

        IloCplex::CplexStatus cs = cplex.getCplexStatus();
        res.iterations = cplex.getNiterations64();
        res.nodes = cplex.getNnodes64();
        res.hasSolution = found;

        if (found) {
            res.obj = cplex.getObjValue();
            res.bound = cplex.getBestObjValue();
            res.gapPct = 100.0 * cplex.getMIPRelativeGap();
            if (cs == IloCplex::Optimal || cs == IloCplex::OptimalTol)
                res.status = "optimalno";
            else
                res.status = "dopustivo";   // nije dokazana optimalnost (npr. istekao limit)

            // Citanje resenja: kome je dodeljen svaki cvor
            std::vector<int> assign(n, -1);
            IloNumArray vals(env);
            for (int i = 0; i < n; ++i) {
                cplex.getValues(vals, x[i]);
                for (int j = 0; j < n; ++j)
                    if (vals[j] > 0.5) { assign[i] = j; break; }
            }
            vals.end();

            std::string msg;
            res.valid = validate(inst, assign, res.obj, msg) ? "da" : "NE";
            if (res.valid == "NE") std::cerr << "UPOZORENJE - resenje nije validno: " << msg << "\n";

            std::ofstream sol(outDir + "/" + tag + ".sol");
            sol << std::fixed << std::setprecision(2) << "rezultat " << res.obj << "\n" << "medijane";
            for (int j = 0; j < n; ++j) if (assign[j] == j) sol << ' ' << j + 1;
            sol << "\n";
            for (int i = 0; i < n; ++i) sol << i + 1 << ' ' << assign[i] + 1 << "\n";
        } else {
            res.bound = cplex.getBestObjValue();
            if (cs == IloCplex::Infeasible || cs == IloCplex::InfOrUnbd)
                res.status = "nedopustivo";
            else
                res.status = "nema_dopustivog";  // za 2h nije nadjeno nijedno dopustivo resenje
        }
    } catch (IloMemoryException&) {
        res.status = "nema_memorije";
        std::cerr << "CPLEX: nedovoljno memorije\n";
    } catch (IloException& e) {
        res.status = "greska";
        std::cerr << "CPLEX greska: " << e << "\n";
    } catch (std::bad_alloc&) {
        res.status = "nema_memorije";
        std::cerr << "Nedovoljno memorije pri pravljenju modela\n";
    }
    env.end();

    appendCsv(csvPath, res);
    std::cout << "  status=" << res.status
              << "  rezultat=" << (res.hasSolution ? std::to_string(res.obj) : "-")
              << "  vreme=" << res.time << "s  iteracije=" << res.iterations
              << "  cvorovi=" << res.nodes << "  validno=" << res.valid << "\n";
    return 0;
}
