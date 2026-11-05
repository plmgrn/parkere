class DigitrafficAPI
{
private:
    DigitrafficAPI();
public:
    static DigitrafficAPI& instance() {
        static DigitrafficAPI obj;
        return obj;
    }
    // TODO: add methods to fetch data from API endpoints as needed
};

// TODO: add more API wrapper singletons as needed
// TODO: create some http request wrapper class with libcurl or some shit or try cpp-httplib