class DigitrafficAPI
{
private:
    DigitrafficAPI();
    static DigitrafficAPI* instance;
public:
    static DigitrafficAPI* instance();
    // TODO: add methods to fetch data from API endpoints as needed
    ~DigitrafficAPI();
};

// TODO: add more API wrapper singletons as needed
