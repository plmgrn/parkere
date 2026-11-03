// Singleton that exposes API methods
class ParkereAPI
{
private:
    ParkereAPI();
    static ParkereAPI* instance;
public:
    static ParkereAPI* instance();
    ~ParkereAPI();
};